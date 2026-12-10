# Review round 1: mmc: omap_hsmmc SDVS context restore (kernel_omap PR #11)

Reviewed head: 3e3ba6fab05a. Tier T3 (hardware path). Reviewers: codex gpt-daybreak-blue-latest at high
effort (reviewer); agy gemini-4-neon-high (red team); Advisor last. One brief with six claims and
their falsifiers.

| Finding | Source | Disposition |
|---|---|---|
| Claims 1, 2, 4, 5, 6 hold (SDVS 0x7 from OR, CAPA lacks VS33, DMAS outside SDVS_MASK, restore runs in a sleepable runtime-resume callback, no later write re-breaks SDVS) | codex and agy | Accepted |
| Claim 3 fails as a universal equivalence: on a UHS SD card with a 3 V supply and 1.8 V signaling, switch_opcond picks SDVS30 while the restore picks SDVS18; the restore is right, the comment overstated | codex | Fixed in ccdf5d2543fc (comment rewritten) |
| ios->vdd is 0 when omap_hsmmc_set_ios() resumes the host on its way to MMC_POWER_OFF, before host->power_mode changes, so (1 << 0) selected SDVS18 where the previous code kept SDVS30 | agy; confirmed at omap_hsmmc.c set_ios (pm_runtime_get_sync precedes the power_mode update) | Fixed in ccdf5d2543fc (nonzero ios->vdd required) |
| The bus-power check read HCTL twice | agy | Fixed in ccdf5d2543fc (one read) |
| No other SDVS write ORs without a clear; omap_hsmmc_conf_bus_power() clears SDVS_MASK | codex and agy | Accepted |
