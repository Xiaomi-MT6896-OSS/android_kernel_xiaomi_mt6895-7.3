// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/cpu.h>
#include <linux/cpufreq.h>
#include <linux/xaga_sched.h>
#include <sched/sched.h>
#include "limits.h"

#define PERIOD_MS 50
struct cluster {
	struct device *dev;
	unsigned long members;
	unsigned int enable, min_cpus, max_cpus, offline_delay_ms;
	unsigned int active_cpus, need_cpus, idle_ms;
};

static struct cluster groups[NR_CPUS];
static DEFINE_MUTEX(ctl_lock);
static void sample(struct work_struct *work);
static DECLARE_DEFERRABLE_WORK(sample_work, sample);

static void sample(struct work_struct *work)
{
	unsigned long mask = 0;
	int id;

	mutex_lock(&ctl_lock);
	for_each_possible_cpu(id) {
		struct cluster *c = &groups[id];
		unsigned long active, selected = 0;
		unsigned int util = 0, runnable = 0, count = 0;
		int cpu;

		if (!c->dev)
			continue;
		active = c->members & cpumask_bits(cpu_active_mask)[0];
		for_each_set_bit(cpu, &active, nr_cpu_ids) {
			struct rq *rq = cpu_rq(cpu);

			util += READ_ONCE(rq->cfs.avg.util_avg);
			runnable += READ_ONCE(rq->nr_running);
		}
		c->need_cpus = xaga_need(util, arch_scale_cpu_capacity(id),
					   runnable, c->min_cpus, c->max_cpus,
					   xaga_frame_boosting());
		if (!c->enable)
			c->need_cpus = hweight_long(active);
		c->active_cpus = xaga_update(c->active_cpus, c->need_cpus,
					      c->offline_delay_ms, &c->idle_ms, PERIOD_MS);
		c->active_cpus = min_t(unsigned int, c->active_cpus, hweight_long(active));
		for_each_set_bit(cpu, &active, nr_cpu_ids) {
			if (count++ >= c->active_cpus)
				break;
			selected |= BIT(cpu);
		}
		mask |= selected;
	}
	xaga_core_set_preferred(mask);
	mutex_unlock(&ctl_lock);
	queue_delayed_work(system_freezable_wq, &sample_work, msecs_to_jiffies(PERIOD_MS));
}

#define SHOW_FIELD(field) \
static ssize_t field##_show(struct device *dev, struct device_attribute *attr, char *buf) \
{ \
	struct cluster *c = &groups[dev->id]; \
	unsigned int value; \
	mutex_lock(&ctl_lock); \
	value = c->field; \
	mutex_unlock(&ctl_lock); \
	return sysfs_emit(buf, "%u\n", value); \
}

#define CONTROL(field, lo, hi) \
SHOW_FIELD(field) \
static ssize_t field##_store(struct device *dev, struct device_attribute *attr, \
			     const char *buf, size_t len) \
{ \
	struct cluster *c = &groups[dev->id]; \
	unsigned int n; \
	int ret = kstrtouint(buf, 10, &n); \
	if (ret) \
		return ret; \
	mutex_lock(&ctl_lock); \
	if (n < (lo) || n > (hi)) \
		ret = -ERANGE; \
	else \
		c->field = n; \
	mutex_unlock(&ctl_lock); \
	return ret ? ret : len; \
} \
static DEVICE_ATTR_RW(field)

CONTROL(enable, 0, 1);
CONTROL(min_cpus, 1, c->max_cpus);
CONTROL(max_cpus, c->min_cpus, hweight_long(c->members));
CONTROL(offline_delay_ms, 0, 10000);
SHOW_FIELD(active_cpus)
SHOW_FIELD(need_cpus)
static DEVICE_ATTR_RO(active_cpus);
static DEVICE_ATTR_RO(need_cpus);

static struct attribute *ctl_attrs[] = {
	&dev_attr_enable.attr, &dev_attr_min_cpus.attr, &dev_attr_max_cpus.attr,
	&dev_attr_offline_delay_ms.attr, &dev_attr_active_cpus.attr,
	&dev_attr_need_cpus.attr, NULL
};
static const struct attribute_group ctl_group = {
	.name = "core_ctl", .attrs = ctl_attrs,
};

static void remove_groups(void)
{
	int id;

	for_each_possible_cpu(id)
		if (groups[id].dev)
			sysfs_remove_group(&groups[id].dev->kobj, &ctl_group);
}

static int __init ctl_init(void)
{
	int cpu, ret = -ENODEV;
	unsigned long seen = 0;

	if (nr_cpu_ids > BITS_PER_LONG)
		return -E2BIG;
	for_each_possible_cpu(cpu) {
		struct cluster *c = &groups[cpu];
		struct cpufreq_policy *p;
		struct device *dev;

		if (seen & BIT(cpu))
			continue;
		dev = get_cpu_device(cpu);
		if (!dev || dev->id != cpu)
			goto fail;
		p = cpufreq_cpu_get(cpu);
		if (!p)
			goto fail;
		c->members = cpumask_bits(p->related_cpus)[0];
		cpufreq_cpu_put(p);
		seen |= c->members;
		c->enable = 1;
		c->active_cpus = c->need_cpus = c->max_cpus = hweight_long(c->members);
		c->min_cpus = cpu ? 1 : min(2U, c->max_cpus);
		c->offline_delay_ms = 250;
		ret = sysfs_create_group(&dev->kobj, &ctl_group);
		if (ret)
			goto fail;
		c->dev = dev;
		ret = -ENODEV;
	}
	queue_delayed_work(system_freezable_wq, &sample_work, 0);
	return 0;
fail:
	remove_groups();
	return ret;
}

static void __exit ctl_exit(void)
{
	cancel_delayed_work_sync(&sample_work);
	xaga_core_set_preferred(~0UL);
	remove_groups();
}
module_init(ctl_init);
module_exit(ctl_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MT6895 load-based cluster wakeup consolidation");
