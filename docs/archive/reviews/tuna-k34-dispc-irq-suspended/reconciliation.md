# Reconciliation: kernel_omap #9, round 1

Head read by every reviewer: 76ec61d80abf. Reviewers: codex (gpt-daybreak-blue-latest, high), grok (default model, second launch; the first failed on --add-dir), agy (gemini-4-hydrogen-high). Fix commit: d5ba797aadb1.

| # | Finding (reviewers) | Disposition | Evidence |
|---|---|---|---|
| 1 | omap_dispc_irq_handler() reads IRQSTATUS/IRQENABLE with no power check; IRQF_SHARED line requested before the first runtime get (grok, agy, codex conjecture) | Access guard in d5ba797 (handler returns IRQ_NONE while regs_powered is clear); branch not exercised: /proc/irq/57/spurious unhandled 0 before and after 20 cycles on job 753, so no IRQENABLE masking at suspend was added | jobs 751 and 753, 40 cycles, 0 aborts, 0 WARNING |
| 2 | Deferred ctx[IRQENABLE] store can be overwritten by SR(IRQENABLE) in save_context; resume programs from registered_isr[] anyway (all three) | Fixed in d5ba797: store removed; comments name registered_isr[] as authority | resume path dispc.c:4352-4360 |
| 3 | Comments: flag described as "registers accessible", abort stated without evidence class (codex, agy, grok) | Fixed in d5ba797 | diff |
| 4 | Final regs_powered branch never observed on device (codex, agy) | Resolved by measurement: job 751, "DSSCOMP: blanked screen" at 379.888 then "IRQ mask 0x0012d640 deferred while suspended" at 379.943, no abort | evidence k34-dispc-musb-r2-751/dispc-cycles.txt |
| 5 | Lost-context resume: RR(IRQENABLE) runs before the table write; an event in that gap can be acked without the new ISR (grok, codex) | Boundary: hypothesis, window of one register sequence; the handler now drops interrupts until regs_powered is set, and the following write clears status only for newly enabled bits. Recorded in the PR residual risk | dispc.c:372, 4352-4360 |
| 6 | omaplfb early-suspend attribution not visible in tree source (codex) | Refuted in part: the panic backtrace is measured; omaplfb is an out-of-tree module (pvr-source) whose early-suspend path calls fb_blank. PR body now names fb_blank as the in-tree entry | original panic symbolization |
| 7 | Commit 76ec61d8 body is one unwrapped line (all three) | Boundary: rewriting a pushed commit needs a force push, which the workspace forbids; new commits wrap at 72 | git log |
| 8 | PR body lacks build command and compiler version; private evidence named without path (codex, agy) | Fixed in the PR body | PR body |
| 9 | DSI shares the unguarded IRQ register pattern (codex, agy conjecture) | Open hypothesis, separate topic: the 3.4 DSI path has no measured fault; cheapest test is a WARN_ON(pm_runtime_suspended()) in _omap_dsi_configure_irqs during sleep cycles | dsi.c:789-1050 |
| 10 | Bowser-only pm_runtime_suspended refusal; remove() path; wait_for_irq timeout while suspended (agy) | No change: tuna builds without MACH_OMAP4_BOWSER; remove() is unreachable on tuna (built-in); a wait while suspended timing out is the existing contract | tuna_defconfig |

Advisor (round 1): items 2-4 confirmed; item 1 accepted as an access guard whose branch is unexercised (spurious counter added in job 753); PR body edits for items 6 and 8 applied with gh pr edit after the Advisor call.

Hosted Codex review of dd176f8 (P1, thread on dispc.c:4310): mask the sources before clearing regs_powered, since a level interrupt raised while DISPC is still clocked would be redelivered unacknowledged. Same mechanism as the Advisor's item 2. Fixed in 144c319: suspend writes IRQENABLE = 0 under irq_lock in the section that clears the flag. Job 757 (144c319 + 4ed4393), RAM boot, kallsyms equal to System.map: 50 sleep/wake cycles with 9 early suspends, 0 aborts, 0 WARNING, /proc/irq/57/spurious unhandled 0 throughout; USB probe PASS at 480.

Hosted Codex re-review of 4a3b598: the P1 thread re-listed with the Fixed reply; new P2 (CONFIG_PM_RUNTIME=n leaves regs_powered false): Refuted, arch/arm/mach-omap2/Kconfig:10 has ARCH_OMAP2PLUS select PM_RUNTIME.
