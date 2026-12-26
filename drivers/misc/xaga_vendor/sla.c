// SPDX-License-Identifier: GPL-2.0
/* Xaga slad IPv4 traffic collector. No packet marking or routing changes. */
#include <linux/module.h>
#include <linux/netfilter_ipv4.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/vmalloc.h>
#include <linux/ip.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <net/ip.h>
#include <net/sock.h>

struct sample {
	u64 ms;
	u32 bytes;
	u16 port;
	u8 direction, end;
};

struct stats {
	u32 magic, capacity, head, reserved;
	struct sample items[1279];
};
static_assert(sizeof(struct stats) == 20480);

struct iface {
	char name[IFNAMSIZ];
	struct stats *ring;
	atomic64_t total;
};

static struct iface devices[16];
static unsigned int count;
static struct proc_dir_entry *root;
static DEFINE_MUTEX(config_lock);
static DEFINE_SPINLOCK(stats_lock);
static unsigned int enabled, rate_on, voip_enable, voip_uid;
static unsigned int address, port, limit_time = 5, max_size = 65535;
static u16 ports[32];
static unsigned int nports;

static unsigned int collect(void *priv, struct sk_buff *skb,
			    const struct nf_hook_state *state)
{
	bool tx = state->hook == NF_INET_LOCAL_OUT;
	const struct net_device *dev = tx ? state->out : state->in;
	struct iphdr iph, *ip;
	struct tcphdr tcp, *th;
	struct udphdr udp, *uh;
	unsigned int off, i, remote, local;
	bool end;
	struct timespec64 now;
	struct stats *r;
	struct sample s, *prev;

	if (!dev || !(READ_ONCE(enabled) || READ_ONCE(voip_enable)))
		return NF_ACCEPT;
	off = skb_network_offset(skb);
	ip = skb_header_pointer(skb, off, sizeof(iph), &iph);
	if (!ip || ip->ihl < 5 || ip_is_fragment(ip))
		return NF_ACCEPT;
	off += ip->ihl * 4;
	if (ip->protocol == IPPROTO_UDP && tx && READ_ONCE(voip_enable)) {
		uh = skb_header_pointer(skb, off, sizeof(udp), &udp);
		if (uh && state->sk && sk_fullsock(state->sk) &&
		    __kuid_val(sk_uid(state->sk)) == READ_ONCE(voip_uid)) {
			spin_lock_bh(&stats_lock);
			address = ntohl(ip->daddr);
			port = ntohs(uh->dest);
			spin_unlock_bh(&stats_lock);
		}
		return NF_ACCEPT;
	}
	if (!READ_ONCE(enabled) || ip->protocol != IPPROTO_TCP)
		return NF_ACCEPT;
	th = skb_header_pointer(skb, off, sizeof(tcp), &tcp);
	if (!th || th->doff < 5)
		return NF_ACCEPT;
	end = th->fin || th->rst;
	if (!end && ntohs(ip->tot_len) <= (ip->ihl + th->doff) * 4)
		return NF_ACCEPT;
	local = ntohs(tx ? th->source : th->dest);
	remote = ntohs(tx ? th->dest : th->source);
	ktime_get_real_ts64(&now);
	s = (struct sample){ now.tv_sec * 1000ULL + now.tv_nsec / 1000000,
			     skb->len + ETH_HLEN, local, tx ? 1 : 2, end };
	spin_lock_bh(&stats_lock);
	for (i = 0; i < nports && ports[i] != remote; i++)
		;
	if (nports && i == nports)
		goto done;
	for (i = 0; i < count; i++)
		if (!strncmp(devices[i].name, dev->name, IFNAMSIZ))
			break;
	if (i == count)
		goto done;
	r = devices[i].ring;
	atomic64_add(skb->len, &devices[i].total);
	prev = &r->items[r->head ? r->head - 1 : ARRAY_SIZE(r->items) - 1];
	if (!tx && !end && !prev->end && prev->direction == 2 &&
	    prev->port == local && s.ms - prev->ms <= limit_time &&
	    (u64)prev->bytes + s.bytes <= max_size) {
		WRITE_ONCE(prev->bytes, prev->bytes + s.bytes);
	} else {
		r->items[r->head] = s;
		smp_store_release(&r->head, (r->head + 1) % ARRAY_SIZE(r->items));
	}
done:
	spin_unlock_bh(&stats_lock);
	return NF_ACCEPT;
}

static const struct nf_hook_ops hooks[] = {
	{ .hook = collect, .pf = NFPROTO_IPV4, .hooknum = NF_INET_LOCAL_IN,
	  .priority = NF_IP_PRI_FILTER + 1 },
	{ .hook = collect, .pf = NFPROTO_IPV4, .hooknum = NF_INET_LOCAL_OUT,
	  .priority = NF_IP_PRI_FILTER + 1 },
};

static ssize_t read_ring(struct file *file, char __user *buf, size_t n, loff_t *pos)
{
	return simple_read_from_buffer(buf, n, pos, pde_data(file_inode(file)),
				       sizeof(struct stats));
}

static int map_ring(struct file *file, struct vm_area_struct *vma)
{
	if (vma->vm_pgoff || vma->vm_end - vma->vm_start != sizeof(struct stats) ||
	    (vma->vm_flags & (VM_WRITE | VM_EXEC)))
		return -EINVAL;
	vm_flags_clear(vma, VM_MAYWRITE | VM_MAYEXEC);
	return remap_vmalloc_range(vma, pde_data(file_inode(file)), 0);
}

static const struct proc_ops ring_ops = {
	.proc_read = read_ring, .proc_mmap = map_ring, .proc_lseek = default_llseek,
};

static int show_total(struct seq_file *m, void *v)
{
	struct iface *d = m->private;

	seq_printf(m, "%lld\n", atomic64_read(&d->total));
	return 0;
}

static int add_iface(char *name)
{
	char path[IFNAMSIZ + 8];
	struct proc_dir_entry *entry;
	struct iface *d;
	unsigned int i;

	if (!dev_valid_name(name))
		return -EINVAL;
	for (i = 0; i < count; i++)
		if (!strcmp(devices[i].name, name))
			return 0;
	if (count == ARRAY_SIZE(devices))
		return -ENOSPC;
	d = devices + count;
	strscpy(d->name, name);
	d->ring = vmalloc_user(sizeof(*d->ring));
	if (!d->ring)
		return -ENOMEM;
	d->ring->magic = 0x686a7379;
	d->ring->capacity = ARRAY_SIZE(d->ring->items);
	snprintf(path, sizeof(path), "%s_stats", name);
	entry = proc_create_single_data(path, 0644, root, show_total, d);
	if (entry) {
		snprintf(path, sizeof(path), "%s_mmap", name);
		if (proc_create_data(path, 0644, root, &ring_ops, d->ring)) {
			spin_lock_bh(&stats_lock);
			count++;
			spin_unlock_bh(&stats_lock);
			return 0;
		}
		proc_remove(entry);
	}
	vfree(d->ring);
	return -ENOMEM;
}

static int show_voip(struct seq_file *m, void *v)
{
	unsigned int a, p;

	spin_lock_bh(&stats_lock);
	a = address;
	p = port;
	spin_unlock_bh(&stats_lock);
	seq_printf(m, "%u,%u", a, p);
	return 0;
}

static int show_config(struct seq_file *m, void *v)
{
	unsigned int i;

	mutex_lock(&config_lock);
	seq_printf(m, "enable=%u\nrate_on=%u\nmax_size=%u\nlimit_time=%u\n",
		   enabled, rate_on, max_size, limit_time);
	seq_printf(m, "voip_enable=%u\nvoip_uid=%u\n", voip_enable, voip_uid);
	for (i = 0; i < nports; i++)
		seq_printf(m, "port=%u\n", ports[i]);
	mutex_unlock(&config_lock);
	return 0;
}

static int config_open(struct inode *inode, struct file *file)
{
	return single_open(file, show_config, NULL);
}

static int configure(char *cmd)
{
	char *value = strchr(cmd, '='), *word;
	u16 list[ARRAY_SIZE(ports)];
	unsigned int n = 0, x, i;

	if (!value)
		return -EINVAL;
	*value++ = 0;
	if (!strcmp(cmd, "iface"))
		return add_iface(value);
	if (!strcmp(cmd, "ports")) {
		while ((word = strsep(&value, ", "))) {
			if (!*word)
				continue;
			if (n == ARRAY_SIZE(list) || kstrtou16(word, 10, &list[n]))
				return -EINVAL;
			n++;
		}
		spin_lock_bh(&stats_lock);
		memcpy(ports, list, n * sizeof(*list));
		nports = n;
		spin_unlock_bh(&stats_lock);
		return 0;
	}
	if (kstrtouint(value, 10, &x))
		return -EINVAL;
	spin_lock_bh(&stats_lock);
	if (!strcmp(cmd, "enable"))
		WRITE_ONCE(enabled, !!x);
	else if (!strcmp(cmd, "rate_on"))
		rate_on = !!x;
	else if (!strcmp(cmd, "voip_enable") || !strcmp(cmd, "voip_uid")) {
		if (!strcmp(cmd, "voip_enable"))
			WRITE_ONCE(voip_enable, !!x);
		else
			WRITE_ONCE(voip_uid, x);
		port = address = 0;
	} else if (!strcmp(cmd, "limit_time"))
		limit_time = min(x, 65535U);
	else if (!strcmp(cmd, "max_size"))
		max_size = min(x, 65535U);
	else if (!strcmp(cmd, "reset_traffic")) {
		for (i = 0; x && i < count; i++)
			atomic64_set(&devices[i].total, 0);
	} else {
		spin_unlock_bh(&stats_lock);
		return -EINVAL;
	}
	spin_unlock_bh(&stats_lock);
	return 0;
}

static ssize_t config_write(struct file *f, const char __user *data,
			    size_t n, loff_t *pos)
{
	char buf[512];
	int ret;

	if (!n || n >= sizeof(buf))
		return -EINVAL;
	if (copy_from_user(buf, data, n))
		return -EFAULT;
	buf[n] = 0;
	mutex_lock(&config_lock);
	ret = configure(strim(buf));
	mutex_unlock(&config_lock);
	return ret ? ret : n;
}

static const struct proc_ops config_ops = {
	.proc_open = config_open, .proc_read = seq_read, .proc_lseek = seq_lseek,
	.proc_release = single_release, .proc_write = config_write,
};

static int __init sla_init(void)
{
	int ret = nf_register_net_hooks(&init_net, hooks, ARRAY_SIZE(hooks));

	if (ret)
		return ret;
	root = proc_mkdir("sla", NULL);
	if (!root || !proc_create_single("sla_voip_state", 0644, root, show_voip) ||
	    !proc_create("config", 0644, root, &config_ops)) {
		proc_remove(root);
		nf_unregister_net_hooks(&init_net, hooks, ARRAY_SIZE(hooks));
		return -ENOMEM;
	}
	return 0;
}

static void __exit sla_exit(void)
{
	unsigned int i;

	nf_unregister_net_hooks(&init_net, hooks, ARRAY_SIZE(hooks));
	proc_remove(root);
	for (i = 0; i < count; i++)
		vfree(devices[i].ring);
}
module_init(sla_init);
module_exit(sla_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Xaga slad IPv4 statistics and VoIP endpoint reporting");
