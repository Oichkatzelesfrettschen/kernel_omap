# Brief: kernel_omap pull request 9 at 76ec61d80abfe7683f13757e15d00f5f9078c09d

Read first: the workspace AGENTS.md, then the sections "Comments, commits and pull-request detail" and "Reviews and merges detail" of workspace/reference.md, then any AGENTS.md in the repository. Work read-only: change no file except your report; never commit, push, stash, fetch, or touch a device; spawn no subagents; use no MCP tools. You may run git, grep, rg, and compilers for a syntax check in a scratch directory outside every repository. Keep each command under 5 minutes.

Material:
- The working directory is a checkout of the pull request head 76ec61d80abfe7683f13757e15d00f5f9078c09d (branch fix/tuna-k34-dispc-irq-suspended).
- The exact pull request diff is pr.diff (from gh pr diff); read it first, since the local base ref may be stale. Read surrounding code in the checkout.
- The pull request body is pr-body.md.

## Claims under review (each is a claim, not a fact; justify or falsify it)

1. dispc.regs_powered is set only while DISPC registers are clocked, and it changes only under dispc.irq_lock inside dispc_runtime_suspend()/dispc_runtime_resume(). Status: source claim. Support: drivers/video/omap2/dss/dispc.c in the diff. Falsifier: a path that reads or writes DISPC_IRQENABLE/IRQSTATUS with the module suspended, or flips the flag outside the lock or outside the PM callbacks (including probe, the context save/restore order, and runtime_resume error paths).
2. _omap_dispc_set_irqs() with regs_powered clear stores the mask in dispc.ctx[DISPC_IRQENABLE/4] and the next dispc_runtime_resume() programs it after restore_context, so no registered ISR loses its enable. Status: source claim. Falsifier: restore_context overwriting the written mask afterward, or a resume path that skips the write.
3. The pre-fix panic (imprecise external abort 0x1406, LR omap_dispc_unregister_isr+0x228, via omapfb_blank from the omaplfb early-suspend path) is the register access this guard removes. Status: measured symbolization plus inference. Falsifier: another DISPC access in that call chain still unguarded (e.g. IRQSTATUS clear, dispc_irq_handler, or omap_dispc_wait_for_irq paths).
4. 58 sleep/wake cycles on two test kernels gave 0 aborts and one natural deferral line. Status: measured (tuna maguro, RAM boot). Falsifier: a reason the measured runs could not have reached the window (then the device evidence carries no weight).
5. The change is correct on kernel 3.4 locking rules: irq_lock is a spinlock taken with irqsave in both callbacks; no sleeping call is made under it. Falsifier: a sleeping call or lock-order inversion with dispc_irq_handler or the runtime PM lock.

## Questions to answer

- Defects: code, comments and commit messages, with file:line. Check comments against the workspace comment rules (no provenance, no stock-vendor product names as reasons, evidence class marked).
- Missing cases: error paths, concurrency, ownership and cleanup the change does not cover.
- Conjecture: a related defect the same mechanism predicts elsewhere in the tree, with its falsifier and cheapest test.

Report ranked by consequence, every finding tied to a file:line or a command with its output, each marked proved, computed, measured or hypothesis. Print the report as your answer, under 150 lines.
