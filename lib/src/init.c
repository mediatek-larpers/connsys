#include <connsys/runtime.h>

#define PLL_LOCK_TIMEOUT_ITERS	50000U

static int g_pll_locked;

int pll_is_locked(void)
{
	return g_pll_locked;
}

static uint32_t cache_total_bytes(uint32_t cfg)
{
	uint32_t sets_enc = (uint32_t)FIELD_GET(NDS32_CM_CFG_SETS_MASK, cfg);
	uint32_t ways = (uint32_t)FIELD_GET(NDS32_CM_CFG_WAYS_MASK, cfg) + 1U;
	uint32_t line_enc = (uint32_t)FIELD_GET(NDS32_CM_CFG_LINE_MASK, cfg);

	if (sets_enc == 7U || line_enc == 0U || line_enc > 5U)
		return 0;

	return (1U << (sets_enc + 6U)) * ways * (1U << (line_enc + 2U));
}

static uint32_t cache_line_bytes(uint32_t cfg)
{
	uint32_t line_enc = (uint32_t)FIELD_GET(NDS32_CM_CFG_LINE_MASK, cfg);

	if (line_enc == 0U || line_enc > 5U)
		return 32U;

	return 1U << (line_enc + 2U);
}

void dcache_wb_all(void)
{
	uint32_t dcm = read_sr("$dcm_cfg");
	uint32_t dsize = cache_total_bytes(dcm);
	uint32_t dline = cache_line_bytes(dcm);
	uint32_t idx;

	for (idx = 0; idx < dsize; idx += dline)
		__asm__ volatile("cctl %0, l1d_ix_wb" :: "r"(idx) : "memory");
	dsb();
}

void dcache_inval_all(void)
{
	uint32_t dcm = read_sr("$dcm_cfg");
	uint32_t dsize = cache_total_bytes(dcm);
	uint32_t dline = cache_line_bytes(dcm);
	uint32_t idx;

	for (idx = 0; idx < dsize; idx += dline)
		__asm__ volatile("cctl %0, l1d_ix_inval" :: "r"(idx) : "memory");
	dsb();
}

void cache_enable(void)
{
	uint32_t icm = read_sr("$icm_cfg");
	uint32_t isize = cache_total_bytes(icm);
	uint32_t iline = cache_line_bytes(icm);
	uint32_t idx;
	uint32_t mmu;
	uint32_t cctl;

	/* Invalidate all I$ and D$ lines before enabling */
	for (idx = 0; idx < isize; idx += iline)
		__asm__ volatile("cctl %0, l1i_ix_inval" :: "r"(idx) : "memory");
	dcache_inval_all();

	/*
	 * NTC0..2 (ROM/ILM/DLM, 0x70000000 EMI, 0x7C000000 PERI, 0x80000000 MMIO) = uncached
	 * NTC3    (0xC0000000..0xFFFFFFFF, i.e. 0xF0000000 EMI) = write-back cacheable
	 */
	mmu = read_sr("$mmu_ctl");
	mmu &= ~NDS32_MMU_CTL_NTC_ALL_MASK;
	mmu |= (uint32_t)FIELD_PREP(NDS32_MMU_CTL_NTC3_MASK, NDS32_MMU_CTL_NTC3_WB);
	write_sr("$mmu_ctl", mmu);
	isb();

	cctl = read_sr("$cache_ctl");
	cctl |= NDS32_CACHE_CTL_IC_EN | NDS32_CACHE_CTL_DC_EN;
	write_sr("$cache_ctl", cctl);
	isb();
}

static int pll_switch(uint32_t req_val, uint32_t pll_sel,
		      uint32_t rdy_bit, uint32_t div_reg,
		      uint32_t mux_sel, uint32_t div_val)
{
	uint32_t timeout = PLL_LOCK_TIMEOUT_ITERS;

	/* Request PLL */
	clrsetbits_le32(CONN_PLL_REQ_CTRL, CONN_PLL_REQ_MASK,
			(uint32_t)FIELD_PREP(CONN_PLL_REQ_MASK, req_val));

	clrsetbits_le32(CONN_TOP_CKGEN_MUX, CKGEN_MUX_PLL_SEL_MASK,
			(uint32_t)FIELD_PREP(CKGEN_MUX_PLL_SEL_MASK, pll_sel));

	clrsetbits_le32(CONN_TOP_CKGEN_MUX, CKGEN_MUX_PLL_REQ_MASK,
			(uint32_t)FIELD_PREP(CKGEN_MUX_PLL_REQ_MASK, CKGEN_MUX_PLL_REQ_ON));

	/* Poll PLL ready status */
	while (!(readl_relaxed(CONN_PLL_RDY_STA) & rdy_bit)) {
		if (--timeout == 0)
			return 0;
	}
	dsb();

	/* Enable and program half-integer divider: mcu_hz = (2 * pll_hz) / (div + 2) */
	setbits_le32(div_reg, CKGEN_DIV_EN);
	setbits_le32(div_reg, CKGEN_DIV_OUT_EN_MASK);
	clrsetbits_le32(div_reg, CKGEN_DIV_VAL_MASK,
			(uint32_t)FIELD_PREP(CKGEN_DIV_VAL_MASK, div_val));

	/* mux */
	clrsetbits_le32(CONN_TOP_CKGEN_MUX, CKGEN_MUX_CLK_MODE_MASK,
			(uint32_t)FIELD_PREP(CKGEN_MUX_CLK_MODE_MASK, CKGEN_MUX_CLK_MODE_PLL));
	setbits_le32(CONN_TOP_CKGEN_MUX, CKGEN_MUX_UPDATE_EN);
	clrsetbits_le32(CONN_TOP_CKGEN_MUX, CKGEN_MUX_SEL_MASK,
			(uint32_t)FIELD_PREP(CKGEN_MUX_SEL_MASK, mux_sel));
	isb();

	g_pll_locked = 1;
	return 1;
}

int pll_enable_wpll(uint32_t div_val)
{
	return pll_switch(CONN_PLL_REQ_WPLL_26M, CKGEN_MUX_PLL_SEL_WPLL,
			  CONN_PLL_RDY_WPLL, CONN_TOP_CKGEN_WPLL_DIV,
			  CKGEN_MUX_SEL_WPLL, div_val);
}

int pll_enable_bpll(uint32_t div_val)
{
	return pll_switch(CONN_PLL_REQ_BPLL, CKGEN_MUX_PLL_SEL_BPLL,
			  CONN_PLL_RDY_BPLL, CONN_TOP_CKGEN_BPLL_DIV,
			  CKGEN_MUX_SEL_BPLL, div_val);
}

void timer_init(void)
{
	/* GPT2: free-running 32.768 kHz */
	writel(GPT_CTRL_EN | GPT2_CTRL_CLK_32K, CONN_MCU_GPT2_CTRL);

	/* GPT4: free-running 1.000 MHz */
	clrsetbits_le32(CONN_MCU_GPT4_CTRL, GPT4_CTRL_PRESCALE_MASK,
			(uint32_t)FIELD_PREP(GPT4_CTRL_PRESCALE_MASK, GPT4_PRESCALE_1MHZ) |
			GPT_CTRL_EN);

	/* NDS32 PFM counter 0: total CPU cycles, no overflow IRQ */
	write_sr("$pfm_ctl", 0U);
	write_sr("$pfmc0", 0U);
	write_sr("$pfm_ctl", NDS32_PFM_CTL_EN0);
	dsb();
}

void early_init(void)
{
	writel(CONN_MCU_BOOT_FLAG_READY, CONN_MCU_BOOT_FLAG);

	timer_init();
	cache_enable();
	pll_enable_wpll(WPLL_DIV_213MHZ);
}

void halt(int status)
{
	for (;;);
}
