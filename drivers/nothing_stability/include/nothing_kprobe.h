#ifndef NOTHING_KPROBE_H
#define NOTHING_KPROBE_H

#include <linux/printk.h>

#define NT_kprobe_info_print(fmt,arg...) \
pr_info("[nt_kprobe_info] "fmt, ##arg)
#define NT_kprobe_err_print(fmt,arg...) \
pr_err("[nt_kprobe_err] "fmt, ##arg)

#define NT_KPROBE_HASH_BITS 8

struct nt_kprobe {
	int monitor_duration;
	atomic_t start_monitor_flag;
	atomic_t monitor_counter;
	atomic_t monitor_count_for_dump;
	struct delayed_work kprobe_monitor_work;
};

struct nt_kprobe_entry {
    struct kprobe kp;
    struct nt_kprobe nt;
    char symbol[KSYM_NAME_LEN];
    struct hlist_node hnode;
};

#endif
