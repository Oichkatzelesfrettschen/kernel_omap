# Review brief: mmc: omap_hsmmc: restore SDVS from the card supply after context loss

First read the workspace AGENTS.md rules for review: report findings with file:line, evidence, and a
falsifier; change no file. Repository: the kernel_omap worktree in the current directory (Linux 3.4,
OMAP4 tuna). Commit under review: 3e3ba6fab05a (diff below). Read drivers/mmc/host/omap_hsmmc.c
in full around omap_hsmmc_context_restore(), omap_hsmmc_switch_opcond(), omap_hsmmc_set_ios(),
omap_start_signal_voltage_switch(), omap_hsmmc_conf_bus_power(), and arch/arm/mach-omap2/hsmmc.c
for the MMC1 controller_flags.

## Claims and their falsifiers

1. Before the fix, a context restore on a dual-voltage MMC1 slot with a 1.8 V VDD eMMC computes
   hctl = SDVS30 and ORs it over SDVS18, giving SDVS 0x7. Falsifier: a code path that clears SDVS
   between switch_opcond and the restore, or ios->signal_voltage already 1.8 V for this eMMC.
2. With SDVS 0x7 and CAPA lacking VS33 (measured CAPA 0x06e90080), the controller leaves SDBP clear
   and no command completes. Measured on device: HCTL 0x00000b10 before, 0x00000e10 after, mmc0 IRQ
   count frozen, mmcqd/0 blocked in mmc_start_req. Falsifier: an OMAP4 TRM statement that SDBP sets
   regardless of SDVS support.
3. The new predicate ((1 << ios->vdd) <= MMC_VDD_23_24 || signal_voltage == 1.8 V) matches the SDVS
   choice of omap_hsmmc_switch_opcond() for every reachable (power_mode, vdd, signal_voltage).
   Falsifier: a reachable state where switch_opcond picks SDVS30 and the restore picks SDVS18, or
   the reverse (for example ios->vdd = 0 while power_mode is not MMC_POWER_OFF, or an SD card at 3 V
   after a UHS 1.8 V signal switch).
4. Clearing SDVS_MASK before the write introduces no regression for the non-dual-volt path
   (hctl = SDVS18) or for DMAS. Falsifier: a bit inside 0xE00 that the driver uses for another field.
5. The added dev_err runs in a context where printing is allowed (runtime-PM resume callback) and does
   not change control flow. Falsifier: a caller that holds a spinlock with IRQs off where the 20 ms
   busy wait or dev_err is unsafe (the busy wait predates the change).
6. Nothing else in the restore (the later signal_voltage == 1.8 V block, the AC12 write) re-breaks
   SDVS. Falsifier: a later write that sets SDVS30 or clears SDBP.

Also report: any other place in this driver that ORs into HCTL's SDVS field without clearing it,
and whether the same bug affects omap_hsmmc_conf_bus_power() at probe or resume.

## Output

A Markdown report: one section per claim with verdict (holds / fails / unproven), file:line
evidence, and any new finding ranked by severity. Be brief.

## Diff

```
commit 3e3ba6fab05a27e0362d2cef2369cf1fce963104
Author: eirikr <151315375+Oichkatzelesfrettschen@users.noreply.github.com>
Date:   Wed Dec 9 18:32:00 2026 -0800

    mmc: omap_hsmmc: restore SDVS from the card supply after context loss
    
    omap_hsmmc_context_restore() picked SDVS30 for a dual-voltage MMC1 slot
    unless ios->signal_voltage was 1.8 V, and ORed it into HCTL over the
    SDVS18 that omap_hsmmc_switch_opcond() set from ios->vdd. A 1.8 V eMMC
    therefore restored HCTL with SDVS 0x7 (SDVS33), which CAPA does not
    advertise, so the controller refused SDBP, the 20 ms wait expired
    silently, and the next request never completed. The restore now selects
    SDVS18 from ios->vdd as switch_opcond() does, clears the SDVS field
    before the write, and reports a bus that stays unpowered.
    
    On tuna the L3INIT power domain, shared with the USB OTG controller,
    reaches retention only after a cable unplug, so each unplug hung mmcqd
    in mmc_start_req with HCTL reading 0x00000e10.
    
    Fixes: 719d18e86b2c ("mmc: omap: Fix Bus voltage during context restore")

diff --git a/drivers/mmc/host/omap_hsmmc.c b/drivers/mmc/host/omap_hsmmc.c
index f7044480bf1b..017be304c0c8 100644
--- a/drivers/mmc/host/omap_hsmmc.c
+++ b/drivers/mmc/host/omap_hsmmc.c
@@ -835,9 +835,16 @@ static int omap_hsmmc_context_restore(struct omap_hsmmc_host *host)
 	}
 #endif
 
+	/* SDVS follows the card supply as omap_hsmmc_switch_opcond() sets it:
+	 * a 1.8 V VDD (ios->vdd at or below MMC_VDD_23_24) or a completed
+	 * 1.8 V signal switch selects SDVS18. The field is cleared before the
+	 * write, because SDVS18 | SDVS30 encodes SDVS33, which CAPA does not
+	 * advertise, and the controller then refuses SDBP.
+	 */
 	if (host->pdata->controller_flags & OMAP_HSMMC_SUPPORTS_DUAL_VOLT) {
 		if (host->power_mode != MMC_POWER_OFF &&
-		    (ios->signal_voltage == MMC_SIGNAL_VOLTAGE_180))
+		    ((1 << ios->vdd) <= MMC_VDD_23_24 ||
+		     ios->signal_voltage == MMC_SIGNAL_VOLTAGE_180))
 			hctl = SDVS18;
 		else
 			hctl = SDVS30;
@@ -850,7 +857,7 @@ static int omap_hsmmc_context_restore(struct omap_hsmmc_host *host)
 		hctl |= DMAS;
 
 	OMAP_HSMMC_WRITE(host->base, HCTL,
-			OMAP_HSMMC_READ(host->base, HCTL) | hctl);
+			(OMAP_HSMMC_READ(host->base, HCTL) & ~SDVS_MASK) | hctl);
 
 	OMAP_HSMMC_WRITE(host->base, CAPA,
 			OMAP_HSMMC_READ(host->base, CAPA) | capa);
@@ -868,6 +875,10 @@ static int omap_hsmmc_context_restore(struct omap_hsmmc_host *host)
 		&& time_before(jiffies, timeout))
 		;
 
+	if (!(OMAP_HSMMC_READ(host->base, HCTL) & SDBP))
+		dev_err(mmc_dev(host->mmc), "SD bus power off after context restore, HCTL 0x%08x\n",
+			OMAP_HSMMC_READ(host->base, HCTL));
+
 	omap_hsmmc_disable_irq(host);
 
 	/* Do not initialize card-specific things if the power is off */
```
