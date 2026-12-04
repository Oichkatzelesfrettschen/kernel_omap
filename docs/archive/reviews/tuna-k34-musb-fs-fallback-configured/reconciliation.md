# Reconciliation: kernel_omap #10, round 1

Head read: 172ec403fa61. Reviewers: codex, grok, agy (as for #9). Fix commit: ac41a5b5008b.

| # | Finding (reviewers) | Disposition | Evidence |
|---|---|---|---|
| 1 | cancel_delayed_work() in 3.4 calls del_timer_sync() from hard IRQ under musb->lock: WARN_ON(in_irq()) and an SMP deadlock path (codex, agy, grok) | Confirmed by measurement and fixed in ac41a5b: __cancel_delayed_work() (del_timer, no wait); the disconnect branch in musb_core.c gets the same change | job 749 log: WARNING at kernel/timer.c:1065 del_timer_sync on the kept path; job 751: 3 probe runs, "link kept", 0 WARNING |
| 2 | Timer fired and work queued: cancel returns 0, fs_fallback stays set, the work drops the configured link (agy, codex) | ac41a5b cleared fs_fallback on every SET_CONFIGURATION, which the Advisor found also clears the latch after a completed cycle (musb_hs_allowed() keys on fs_fallback). Fixed in 4ed4393: fs_cycle_pending marks a scheduled cycle; configuration keeps the link only while it is set; the work reads and clears it under musb->lock | job 753: 2 of 2 probe PASS, 0 WARNING; the no-configure path (cycle runs, latch stays) not run: needs host root to deauthorize the port |
| 3 | work.func guard redundant (codex, agy) | Fixed: guard removed; fs_fallback is set only after musb_gadget_setup() initialized the work | musb_gadget.c:1958, 2306 |
| 4 | USB_GADGET_DELAYED_STATUS counts as configured before the status stage (codex, agy) | Boundary: the composite driver accepted the configuration; a reset before completion re-arms the reset count from 0 and the fallback stays reachable after the hs_reset_limit next resets | composite.c |
| 5 | Pullup toggle leaves fs_fallback latched (grok, agy conjecture) | Open: in every probe run the kept-link path had already cleared the latch before the next toggle, so the runs do not test it; DISCONNECT clears the latch when the pullup drop raises it (musb_core.c:752-756), unmeasured | Advisor |
| 6 | Commit body unwrapped; PR body called cancel_delayed_work safe and omitted the warning (all) | Body fixed; old commit body is a force-push boundary | PR body |

Advisor (round 1): item 1 confirmed; item 2's first fix was a regression, replaced by 4ed4393; item 5 re-opened. PR body edited after the Advisor call.

No-configure path (Advisor's route): test-only commit with the fallback delay at 20 ms, never pushed, stacked on each head.
- job 755 (4ed4393 + test commit): "attaching at full speed", no "link kept", host port 12 at +15 s and +35 s; host log: HS attempt then FS attach about 1 s later, no descriptor -110; a second android_usb toggle reattached at 12, so the latch survives a software reconnect.
- job 756 (ac41a5b + test commit, known-bad control): "configured at full speed during the fallback delay; link kept", and the second toggle reattached at 480: the latch was cleared, as the Advisor predicted.
Item 5 settled by measurement: on the head, the latch persists across a device-initiated pullup toggle (no DISCONNECT interrupt reaches musb_stage0_irq in that case); it ends at a bus-level disconnect. Recorded as residual risk.
Sync cancel sites (musb_core.c:1036, 2392; musb_gadget.c:1998, 2127) can leave fs_cycle_pending set with no work queued; the stale flag lets a later configuration clear the latch, the pre-4ed4393 behaviour. Recorded as residual risk.
