#include <linux/input/tp_common.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/seq_file.h>

bool capacitive_keys_enabled;
struct kobject *touchpanel_kobj;

#define TS_ENABLE_FOPS(type)                                                   \
	int tp_common_set_##type##_ops(struct tp_common_ops *ops)              \
	{                                                                      \
		static struct kobj_attribute kattr =                           \
			__ATTR(type, (S_IWUSR | S_IRUGO), NULL, NULL);         \
		kattr.show = ops->show;                                        \
		kattr.store = ops->store;                                      \
		return sysfs_create_file(touchpanel_kobj, &kattr.attr);        \
	}

TS_ENABLE_FOPS(capacitive_keys)
TS_ENABLE_FOPS(double_tap)
TS_ENABLE_FOPS(reversed_keys)

/*
 * /proc/touchpanel/double_tap_enable — Oplus/ColorOS port-ROM compatibility shim.
 * Reads/writes the same nvt_gesture_flag / fts gesture_mode that
 * /sys/touchpanel/double_tap already controls via tp_common_ops.
 * The tp_common_ops pointer is set by the IC driver after probe.
 */
static struct tp_common_ops *dt_ops_ref;

int tp_common_set_double_tap_ops_ext(struct tp_common_ops *ops)
{
	dt_ops_ref = ops;
	return 0;
}
EXPORT_SYMBOL(tp_common_set_double_tap_ops_ext);

static int dt_proc_show(struct seq_file *m, void *v)
{
	char buf[8] = "0\n";
	if (dt_ops_ref && dt_ops_ref->show)
		dt_ops_ref->show(touchpanel_kobj, NULL, buf);
	seq_printf(m, "%s", buf);
	return 0;
}

static int dt_proc_open(struct inode *inode, struct file *file)
{
	return single_open(file, dt_proc_show, NULL);
}

static ssize_t dt_proc_write(struct file *file, const char __user *buf,
			     size_t count, loff_t *ppos)
{
	char tmp[4];
	if (count > sizeof(tmp) - 1)
		count = sizeof(tmp) - 1;
	if (copy_from_user(tmp, buf, count))
		return -EFAULT;
	tmp[count] = '\0';
	if (dt_ops_ref && dt_ops_ref->store)
		dt_ops_ref->store(touchpanel_kobj, NULL, tmp, count);
	return count;
}

static const struct file_operations dt_proc_fops = {
	.owner   = THIS_MODULE,
	.open    = dt_proc_open,
	.read    = seq_read,
	.write   = dt_proc_write,
	.llseek  = seq_lseek,
	.release = single_release,
};

static int __init tp_common_init(void)
{
	struct proc_dir_entry *tp_dir, *dt_entry;

	touchpanel_kobj = kobject_create_and_add("touchpanel", NULL);
	if (!touchpanel_kobj)
		return -ENOMEM;

	/* /proc/touchpanel/double_tap_enable for Oplus/ColorOS port ROMs */
	tp_dir = proc_mkdir("touchpanel", NULL);
	if (!tp_dir)
		goto out;
	dt_entry = proc_create("double_tap_enable", 0664, tp_dir, &dt_proc_fops);
	if (!dt_entry)
		pr_warn("tp_common: failed to create /proc/touchpanel/double_tap_enable\n");
out:
	return 0;
}

core_initcall(tp_common_init);