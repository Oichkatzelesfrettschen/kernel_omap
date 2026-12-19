/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Test-only boot watchdog: tuna_bootwatch.secs=N on the command line dumps
 * every task and warm-restarts N seconds after boot unless
 * /sys/module/tuna_bootwatch/parameters/cancel is set first, so the RAM
 * console carries the log of a boot that never reaches adb.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/notifier.h>
#include <linux/reboot.h>
#include <linux/sched.h>
#include <linux/workqueue.h>

static unsigned int secs;
module_param(secs, uint, 0444);

static bool cancel;
module_param(cancel, bool, 0644);

static void bootwatch_fire(struct work_struct *work)
{
	if (cancel) {
		pr_info("tuna_bootwatch: cancelled\n");
		return;
	}
	pr_emerg("tuna_bootwatch: %u s elapsed; task dump and warm restart\n", secs);
	show_state_filter(0);
	pr_emerg("tuna_bootwatch: restarting to the bootloader\n");
	/* The reboot notifiers store the bootloader flag in SAR RAM; the
	 * device shutdown pass of kernel_restart() is skipped, since a driver
	 * can hold the lock a stalled task waits on. */
	blocking_notifier_call_chain(&reboot_notifier_list, SYS_RESTART,
				     "bootloader");
	machine_restart("bootloader");
}

static DECLARE_DELAYED_WORK(bootwatch_work, bootwatch_fire);

static int __init bootwatch_init(void)
{
	if (secs) {
		pr_info("tuna_bootwatch: armed for %u s\n", secs);
		schedule_delayed_work(&bootwatch_work, secs * HZ);
	}
	return 0;
}
late_initcall(bootwatch_init);
