# ACPI: Aggressive Coprocessor Power reductIon
## Abstract
Modern embedded Linux deployments rely heavily on power-hungry Application Processors (APs), leaving numerous on-die microcontrollers severely underutilized. Extending our prior investigation into Turing-complete display command execution engines [1], we introduce ACPI (*Aggressive Coprocessor Power reductIon*), a new architectural paradigm that replaces proprietary connectivity firmware with general-purpose Linux execution and powers down ARM cores entirely. Leveraging the widely beloved Andes NDS32 ISA, ACPI achieves full upstream Linux bring-up under RV32IMA emulation in just 40 seconds, while sustaining up to 20 FPS in *Delicious Outstanding Ordinary Machine* (DOOM) under in-house optimization passes.

## I. Introduction
Historically vendors used mobile connectivity subsystems for tasks such as Wi-Fi and Bluetooth baseband management. We challenge this assumption. While our foundational GCE architecture demonstrated the strict theoretical viability of AP-less Linux execution [1], its single-core exection unit suffered from low performance and obscure ISA.

To overcome these bottlenecks, ACPI migrates general-purpose computing onto the MT6768 CONNSYS domain, powered by an Andes N968A core. To make our work harder, MediaTek intentionally cut off FPU, DSP, string and other performance extensions from the core. Nevertheless, by using PLL for MCU clock, ACPI attains ~280 DMIPS, rendering the main AP complex functionally obsolete for mission-critical workloads such as DOOM.

***YouTube demo: https://youtu.be/LBbxHKVJPWw***

## II. Compiler infrastructure
Unlike GCE, which required custom LLVM fork, ACPI works with any NDS32 compiler, delivering quick and painless debugging. By using our VIaUCL (*Very Important and Useful Connsys Lib*), it is possible to embed PLL and cache enablement into any bare-metal application. Thanks to AGPLv3 license, the library also makes developers to open source their work, leaving no room for closed-source blobs.

## III. Installation
It's necessary to use MediaTek MT6768 Mainline Kernel fork with our in-house Kernel Patch and Kernel Driver. You can compile the `mtk-connsys.c` module and prepare devicetree using the following patch:
```diff
diff --git a/arch/arm64/boot/dts/mediatek/mt6768.dtsi b/arch/arm64/boot/dts/mediatek/mt6768.dtsi
index aa641c6d62e0..a79544875196 100644
--- a/arch/arm64/boot/dts/mediatek/mt6768.dtsi
+++ b/arch/arm64/boot/dts/mediatek/mt6768.dtsi
@@ -2875,3 +2875,31 @@ timer {
 			     <GIC_PPI 12 IRQ_TYPE_LEVEL_LOW 0>;
 	};
 };
+
+/ {
+	reserved-memory {
+		#address-cells = <2>;
+		#size-cells = <2>;
+		ranges;
+
+		connsys_mem: connsys-reserved {
+			no-map;
+			size = <0 0x2000000>;
+			alignment = <0 0x1000000>;
+			alloc-ranges = <0 0x40000000 0 0x80000000>;
+		};
+	};
+};
+&{/soc} {
+	connsys: connsys@18000000 {
+		compatible = "mediatek,mt6768-connsys";
+		reg = <0 0x18000000 0 0x100000>;
+		memory-region = <&connsys_mem>;
+		power-domains = <&spm MT6768_POWER_DOMAIN_CONN>;
+		resets = <&watchdog MT6768_TOPRGU_CONN_RST>,
+			 <&watchdog MT6768_TOPRGU_CONN_MCU_RST>;
+		reset-names = "conn", "conn_mcu";
+		mediatek,infracfg = <&infracfg_ao>;
+		mediatek,scpsys = <&scpsys>;
+	};
+};
```

Next, it's necessary to install NDS32 toolchain and clone the following repositories:
- [Our in-house Linux Kernel for CONNSYS MCU](https://github.com/mediatek-larpers/linux-riscv)
- [Our in-house doom-cli fork with proprietary optimizations](https://github.com/mediatek-larpers/doom-connsys)
- [Buildroot for initramfs and soft float support](https://github.com/rva3/buildroot)
- [RV32IMA emulator base](https://github.com/cnlohr/mini-rv32ima)
- [DOOM base](https://github.com/ludocode/doom-cli)

At the end, the directory top-level structure must include `dhrystone`, `doom`, `doom-cli`, `lib`, `linux`, `mini-rv32ima` and `rv32emu`.

After kernel module is build, it's possible to compile target programs, for example DOOM, using `make clean all DOOM_COLUMNS=100` command. For linux, it's necessary to use mini-rv32ima wrapper called rv32emu. It can be built using `make linux-blob` once the kernel image is ready.
It's also possible to build dhrystone using `make` command.

Once the binary is ready, it can be transferred onto device and ran with `dd if=blob.bin of=/dev/connsys bs=32M`. Raw PC counter is available using `cat /dev/connsys` and it's possible to halt
MCU using `echo stop > /dev/connsys`

## IV. Troubleshooting
Due to our limited budget, a painless experience cannot be guaranteed for everyone. You may encounter the following issues:
### Linux is not building initramfs
Update the built-in initramfs path to point to your Buildroot image.
### Low DOOM FPS
Apply our well-known UART overclocking technique to 4M baud using [our in-house script](https://github.com/rva3/gce/blob/master/demos/baud.py).
### UART-less setup
Our methodology strictly prohibits such environments.

## V. References
[1] MediaTek MT6768 Department. of MediaTek MT6572 Mainline Inc., "Turning a display offloading engine into a primary core" 2026.

---

## Core
- NDS32 N968A
- 32K L1 I & D cache
- v2 ISA despite v3 on web for N968A. Includes 16-bit regs (RDREG), DIV, MAC, PFM, EDM. Doesn't have perf, perf2, string, FPU, DSP and others.

## SRAM
- 0x00000000 - instructions (1 MiB)
- 0x02000000 - data (1 MiB)
- 0x00300000 - SYSRAM

## DRAM access
- 16 MiB windows
- 0x70000000 - uncached
- 0xF0000000 - cached

AP MMIO (INFRA remap):
- 16 MiB windows
- 0x11000000..0x12000000 => 0x7C000000..0x7E000000 (uncached)
- 0x11000000..0x12000000 => 0xFC000000..0xFE000000 (cached)

Peripherals:
- Performance monitor

- 0x80000000 - MMIO base, CONN_MCU_CFG, linear AP mapping
  - MCU PC profiler at +0x104
  - 0x500 - entry jump address
  - 0x600 - boot flag

- 0x80023000 or 0x80020000 - some control base?
  - Kind of apmixed but for connsys? There's gate or some control register at `0x80023004` for PLL source input

- 0x81021000 - Clock controller base (CONN_TOP_CKGEN), 0x180C1000 for AP
  - WPLL - CPU high-speed clock source (clock range = ?)
  - BPLL - internal bus PLL?
  - +0x100 - CPU GF mux - `[6:4]: 0 - XTAL, 5 - BPLL, 6 - WPLL` & PLL request - `[9:8]`, PLL sel - `[13:12]: 0 - BPLL, 1 - WPLL`
  - +0x108 - BPLL divider (`[13:8]`)
  - +0x10C - WPLL divider (`[13:8]`)

- 0x81050000 - timer
  - 5 timers. GPT0-1 - clockevent, GPT2 & 4 - clocksource, GPT3 - RTOS tick
  - +0x00 - IRQ status
  - +0x04 - IRQ EN select - `[0] - GPT0, [1] - GPT2`
  - GPT0 (clockevent):
    - +0x10 - ctrl - `[0] - enable, [1] - repeat, [2] - input clock selection`
    - +0x14 - compare/init
    - +0x40 - count

  - GPT1 (clockevent):
    - +0x20 - ctrl
    - +0x24 - compare/init
    - +0x44 - count

  - GPT2 (clocksource):
    - +0x30 - ctrl - 1 KHz (ctrl = 1), 32 KHz (ctrl = 3)
    - +0x34 - count

  - GPT3 (RTOS):
    - +0x50 - ctrl
  
  - GPT4 (clocksource):
    - +0x60 - ctrl - 1 MHz (ctrl = 0x33). Probably can tick on higher clock (up to 13 MHz, div = 1 doesn't work). Fed from global clk26m?
    - +0x64 - count

Performance:
- `mcu_hz = (640 MHz * 2) / (div + 2)`. Up to 238 MHz
- WPLL up to 237.7 MHz (maybe can do more?)

- 26 MHz (reset value): ~34.1 DMIPS
- 213.33 MHz (WPLL div=4): ~280 DMIPS

---
## License
Our in-house code is licensed under [AGPLv3](./LICENSE.agpl), documentation (including markdown files) - under [CC BY NC SA 4.0](./LICENSE.cc). Linux kernel patch and driver are licensed under GPLv2.
