#include <linux/atomic.h>
#include <linux/blkdev.h>
#include <linux/fcntl.h>
#include <linux/fs.h>
#include <linux/kallsyms.h>
#include <linux/kdev_t.h>
#include <linux/kernel.h>
#include <linux/kprobes.h>
#include <linux/limits.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/namei.h>
#include <linux/proc_fs.h>
#include <linux/sched/debug.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/version.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/seq_file.h>
#include <linux/hashtable.h>
#include <linux/uaccess.h>

#include "include/nothing_kprobe.h"

struct proc_dir_entry *root = NULL;
struct proc_dir_entry *enable_node = NULL;

static DEFINE_HASHTABLE(nt_kprobe_ht, NT_KPROBE_HASH_BITS);
static DEFINE_MUTEX(nt_kprobe_lock);

static u32 nt_kprobe_hash_key(const char *symbol) {
	return full_name_hash(NULL, symbol, strlen(symbol));
}

static struct nt_kprobe_entry* nt_kprobe_lookup(const char *symbol) {
	struct nt_kprobe_entry *entry;
	u32 key = nt_kprobe_hash_key(symbol);

	hash_for_each_possible(nt_kprobe_ht, entry, hnode, key) {
		if (!strcmp(entry->symbol, symbol))
			return entry;
	}
	return NULL;
}

static void kprobe_monitor_work_cb(struct work_struct *work)
{
	struct nt_kprobe *nt =
		container_of(to_delayed_work(work),
				struct nt_kprobe,
				kprobe_monitor_work);

	atomic_set(&nt->start_monitor_flag, 0);
	atomic_set(&nt->monitor_counter, 0);

	struct nt_kprobe_entry *entry =
		container_of(nt, struct nt_kprobe_entry, nt);

	NT_kprobe_info_print("monitor symbol: %s, monitor duration timeout\n", entry->symbol);
}

static void post_entry_handler(struct kprobe *kp,
								struct pt_regs *regs,
								unsigned long flags) {
	struct nt_kprobe_entry *entry =
		container_of(kp, struct nt_kprobe_entry, kp);

	atomic_inc(&entry->nt.monitor_counter);

	if (atomic_read(&entry->nt.start_monitor_flag) &&
		atomic_read(&entry->nt.monitor_counter) >=
		atomic_read(&entry->nt.monitor_count_for_dump)) {
		NT_kprobe_info_print("symbol: %s trigger dump\n", entry->symbol);
		BUG_ON(1);
	}

	if (atomic_cmpxchg(&entry->nt.start_monitor_flag, 0, 1) == 0) {
		NT_kprobe_info_print("start monitor symbol: %s\n", entry->symbol);
		schedule_delayed_work(&entry->nt.kprobe_monitor_work,
			msecs_to_jiffies(entry->nt.monitor_duration * 1000));
	} else
		NT_kprobe_info_print("%s symbol: %s active again\n", __func__, entry->symbol);
}

static int insert_kprobe(const char *symbol,
						int duration, int dump_cnt)
{
	struct nt_kprobe_entry *entry;
	u32 key;
	int ret;

	mutex_lock(&nt_kprobe_lock);

	if (nt_kprobe_lookup(symbol)) {
		mutex_unlock(&nt_kprobe_lock);
		NT_kprobe_info_print("kprobe symbol %s exists\n", symbol);
		return -EEXIST;
	}

	entry = kvzalloc(sizeof(*entry), GFP_KERNEL);
	if (!entry) {
		mutex_unlock(&nt_kprobe_lock);
		return -ENOMEM;
	}

	strlcpy(entry->symbol, symbol, KSYM_NAME_LEN);

	entry->kp.symbol_name  = entry->symbol;
	entry->kp.post_handler = post_entry_handler;

	entry->nt.monitor_duration = duration;
	atomic_set(&entry->nt.monitor_counter, 0);
	atomic_set(&entry->nt.start_monitor_flag, 0);
	atomic_set(&entry->nt.monitor_count_for_dump, dump_cnt);

	INIT_DELAYED_WORK(&entry->nt.kprobe_monitor_work, kprobe_monitor_work_cb);

	ret = register_kprobe(&entry->kp);
	if (ret) {
		kvfree(entry);
		mutex_unlock(&nt_kprobe_lock);
		NT_kprobe_info_print("register_kprobe failed: %s\n", symbol);
		return ret;
	}

	key = nt_kprobe_hash_key(entry->symbol);
	hash_add(nt_kprobe_ht, &entry->hnode, key);

	mutex_unlock(&nt_kprobe_lock);

	NT_kprobe_info_print("%s: kprobe added: %s symbol\n", __func__, symbol);
	return 0;
}

void remove_kprobe(char *symbol) {
	struct nt_kprobe_entry *entry;

	mutex_lock(&nt_kprobe_lock);

	entry = nt_kprobe_lookup(symbol);
	if (!entry) {
		mutex_unlock(&nt_kprobe_lock);
		NT_kprobe_info_print("kprobe not found: %s\n", symbol);
		return;
	}

	hash_del(&entry->hnode);
	unregister_kprobe(&entry->kp);
	cancel_delayed_work_sync(&entry->nt.kprobe_monitor_work);
	kvfree(entry);

	mutex_unlock(&nt_kprobe_lock);

	NT_kprobe_info_print("kprobe removed: %s symbol\n", symbol);
}

static int enable_proc_show(struct seq_file *m, void *v) {
	struct nt_kprobe_entry *entry;
	int bkt;

	mutex_lock(&nt_kprobe_lock);

	hash_for_each(nt_kprobe_ht, bkt, entry, hnode) {
		seq_printf(m, "%s 1 %d %d\n",
					entry->symbol,
					entry->nt.monitor_duration,
					atomic_read(&entry->nt.monitor_count_for_dump));
	}

	mutex_unlock(&nt_kprobe_lock);
	return 0;
}

static int enable_proc_open(struct inode *inode, struct file *file) {
	return single_open(file, enable_proc_show, NULL);
}

static ssize_t enable_proc_write(struct file *file,
	const char __user *user_buffer, size_t count, loff_t *ppos) {
	char buffer[SZ_128] = {0};
	int enable_value = 0, insert_ret = 0, dump_cnt = 0, monitor_duration = 0;
	char symbol[KSYM_NAME_LEN];

    if (count >= sizeof(buffer))
		return -EINVAL;

	if (copy_from_user(buffer, user_buffer, count))
		return -EFAULT;

	if (sscanf(buffer, "%s %d %d %d", symbol,
			&enable_value, &monitor_duration, &dump_cnt) == 4) {
		if (enable_value == 1) {
			insert_ret = insert_kprobe(symbol, monitor_duration, dump_cnt);
			if (insert_ret < 0) {
				NT_kprobe_info_print("%s: insert_kprobe fail\n", __func__);
				return (ssize_t)insert_ret;
			}
			NT_kprobe_info_print("%s: symbol: %s, monitor_duration: %d, dump_cnt: %d\n",
						__func__, symbol, monitor_duration, dump_cnt);
		} else if (enable_value == 0) {
			remove_kprobe(symbol);
		} else {
			NT_kprobe_info_print("%s: enable_value :%d invalid\n",
									__func__, enable_value);
		}
	} else {
		NT_kprobe_info_print("%s: parsing error\n", __func__);
	}

	return count;
}

static const struct proc_ops enable_proc_ops = {
	.proc_open    = enable_proc_open,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
	.proc_write   = enable_proc_write,
};

static int create_file_node(void)
{
	root = proc_mkdir("nt_kprobe", NULL);
	if (!root){
		NT_kprobe_info_print("mkdir nt_kprobe node failed!\n");
		return 1;
	}

	enable_node = proc_create("enable", 0664, root, &enable_proc_ops);
	if (!enable_node) {
		NT_kprobe_info_print("create enable_node node failed!\n");
		proc_remove(root);
		return 1;
	}

	return 0;
}

static int __init nt_kprobe_init(void)
{
	if (create_file_node()) {
		NT_kprobe_info_print("%s fail\n", __func__);
		return -ENOMEM;
	} else
		NT_kprobe_info_print("%s done\n", __func__);

	hash_init(nt_kprobe_ht);

	return 0;
}

static void __exit nt_kprobe_exit(void)
{
	struct nt_kprobe_entry *entry;
	struct hlist_node *tmp;
	int bkt;

	mutex_lock(&nt_kprobe_lock);
	hash_for_each_safe(nt_kprobe_ht, bkt, tmp, entry, hnode) {
		hash_del(&entry->hnode);
		unregister_kprobe(&entry->kp);
		cancel_delayed_work_sync(&entry->nt.kprobe_monitor_work);
		kvfree(entry);
	}
	mutex_unlock(&nt_kprobe_lock);

	if (enable_node)
		proc_remove(enable_node);
	if (root)
		proc_remove(root);

	NT_kprobe_info_print("%s: done\n", __func__);

	return;
}

module_init(nt_kprobe_init);
module_exit(nt_kprobe_exit);

MODULE_LICENSE("GPL v2");
MODULE_LICENSE("Dual BSD/GPL");
MODULE_AUTHOR("<BSP_CORE@nothing.tech>");
MODULE_DESCRIPTION("NOTHING KPROBE");