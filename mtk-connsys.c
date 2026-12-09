/*
 * Usage:
 * dd if=blob.bin of=/dev/connsys bs=32M
 * cat /dev/connsys
 * echo stop > /dev/connsys
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/mfd/syscon.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_reserved_mem.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/regmap.h>
#include <linux/regulator/consumer.h>
#include <linux/reset.h>
#include <linux/uaccess.h>

/* INFRACFG_AO */
#define INFRA_TOPAXI_PROTECTEN_CLR	0x02a4
#define INFRA_TOPAXI_PROTECTEN_1_CLR	0x02ac
#define INFRA_CONN_PROT0_MASK		(BIT(13) | BIT(14) | BIT(16))
#define INFRA_CONN_PROT1_MASK		BIT(18)
#define INFRA_CONN_EMI_MAPPING		0x0380	/* [11:0]  = EMI base >> 24 */
#define INFRA_CONN_PERI_MAPPING		0x0388	/* [27:16] = PERI base >> 24 */

/* SPM */
#define SPM_POWERON_CONFIG_EN		0x0000
#define SPM_POWERON_CONFIG_MAGIC	0x0b160001
#define SPM_AP_STANDBY_CON		0x0014
#define SPM_CONN_MASK_B			BIT(28)
#define SPM_SRC_MASK			0x00bc
#define SPM_CONN_SRCCLKENA_INFRA_MASK_B	BIT(11)
#define SPM_CONN_APSRCREQ_INFRA_MASK_B	BIT(16)
#define SPM_CONN_INFRA_REQ_MASK_B	BIT(22)
#define SPM_SRC2_MASK			0x00c0
#define SPM_CONN_DDR_EN_MASK_B		BIT(2)
#define SPM_SRC3_MASK			0x00e0
#define SPM_CONN_DDR_EN_2_MASK_B	BIT(2)
#define SPM_CONN_APSRC_OFFSET		0x06f8
#define SPM_CONN_APSRC_VALUE		0x00000005
#define SPM_CONN_DDR_EN_OFFSET		0x06fc
#define SPM_CONN_DDR_EN_VALUE		0x00050505

/* CONNSYS MMIO */
#define CONNSYS_DEFAULT_PHYS		0x18000000
#define CONNSYS_DEFAULT_SIZE		0x00100000

#define CONN_MCU_CFG_OFF		0x00002000
#define CONN_MCU_HW_ID			(CONN_MCU_CFG_OFF + 0x000)
#define CONN_MCU_FW_ID			(CONN_MCU_CFG_OFF + 0x004)
#define CONN_MCU_SW_IRQ			(CONN_MCU_CFG_OFF + 0x150)
#define CONN_MCU_EMI_CTRL_BIT		BIT(21)	/* clear for HW EMI mode */
#define CONN_MCU_ENTRY_ADDR		(CONN_MCU_CFG_OFF + 0x500)
#define CONN_MCU_BOOT_FLAG		(CONN_MCU_CFG_OFF + 0x600)

#define CONN_HIF_ON_OFF			0x00007000
#define CONN_HIF_ON_CLK_CTL		(CONN_HIF_ON_OFF + 0x000)
#define CONN_HIF_ON_CLK_CHECK_VAL	0x00030000
#define CONN_HIF_ON_CPUPCR		(CONN_HIF_ON_OFF + 0x104)

#define CONN_MCU_SYSRAM_OFF		0x00080000

#define CONN_TOP_MISC_OFF		0x000b1000
#define CONN_TOP_IP_VER			(CONN_TOP_MISC_OFF + 0x010)
#define CONN_TOP_IP_VER_EXPECTED	0x10020501

#define CONN_TOP_MISC_ON		0x000c1000
#define CONN_TOP_TOPPOSE_RESTORE	(CONN_TOP_MISC_ON + 0x600)
#define CONN_TOP_TOPPOSE_RESTORE_BIT	BIT(23)

struct mtk_connsys {
	struct device *dev;
	struct regmap *infracfg_ao;
	struct regmap *scpsys;
	struct reset_control *rst_conn;
	struct reset_control *rst_conn_mcu;

	void __iomem *base;

	void *mem_virt;
	phys_addr_t mem_phys;
	resource_size_t mem_size;
	size_t loaded_size;

	bool running;
	bool powered;
	struct mutex lock;
	struct miscdevice misc;
};

static void mtk_connsys_setup_remap(struct mtk_connsys *cs)
{
	u32 emi_bank = (cs->mem_phys >> 24) & 0xfff;
	u32 peri_bank = (0x11 & 0xfff) << 16; // UART0
	u32 reg1 = 0, reg2 = 0;

	regmap_update_bits(cs->infracfg_ao, INFRA_CONN_EMI_MAPPING,
			   0x00000fff, emi_bank);
	regmap_update_bits(cs->infracfg_ao, INFRA_CONN_PERI_MAPPING,
			   0x0fff0000, peri_bank);

	regmap_read(cs->infracfg_ao, INFRA_CONN_EMI_MAPPING, &reg1);
	regmap_read(cs->infracfg_ao, INFRA_CONN_PERI_MAPPING, &reg2);
}

static void mtk_connsys_stop_cpu(struct mtk_connsys *cs)
{
	if (!cs->running)
		return;

	reset_control_assert(cs->rst_conn_mcu);
	reset_control_assert(cs->rst_conn);
	cs->running = false;
}

static void mtk_connsys_power_off(struct mtk_connsys *cs)
{
	mtk_connsys_stop_cpu(cs);

	if (!cs->powered)
		return;

	pm_runtime_put_sync(cs->dev);
	reset_control_assert(cs->rst_conn);

	cs->powered = false;
}

static int mtk_connsys_start(struct mtk_connsys *cs)
{
	u32 ip_ver = 0, hw_id, fw_id, val;
	int ret;

	mtk_connsys_setup_remap(cs);

	reset_control_assert(cs->rst_conn_mcu);
	if (cs->powered) {
		reset_control_assert(cs->rst_conn);
		udelay(50);
	}

	if (!cs->powered) {
		ret = pm_runtime_resume_and_get(cs->dev);
		if (ret)
			return ret;

		cs->powered = true;
	}

	reset_control_deassert(cs->rst_conn);
	regmap_write(cs->infracfg_ao, INFRA_TOPAXI_PROTECTEN_CLR,
		     INFRA_CONN_PROT0_MASK);
	regmap_write(cs->infracfg_ao, INFRA_TOPAXI_PROTECTEN_1_CLR,
		     INFRA_CONN_PROT1_MASK);

	// ugh
	if (cs->scpsys) {
		regmap_write(cs->scpsys, SPM_POWERON_CONFIG_EN,
			     SPM_POWERON_CONFIG_MAGIC);
		regmap_set_bits(cs->scpsys, SPM_AP_STANDBY_CON,
				SPM_CONN_MASK_B);
		regmap_set_bits(cs->scpsys, SPM_SRC_MASK,
				SPM_CONN_SRCCLKENA_INFRA_MASK_B |
				SPM_CONN_APSRCREQ_INFRA_MASK_B |
				SPM_CONN_INFRA_REQ_MASK_B);
		regmap_set_bits(cs->scpsys, SPM_SRC2_MASK,
				SPM_CONN_DDR_EN_MASK_B);
		regmap_set_bits(cs->scpsys, SPM_SRC3_MASK,
				SPM_CONN_DDR_EN_2_MASK_B);
		regmap_write(cs->scpsys, SPM_CONN_APSRC_OFFSET,
			     SPM_CONN_APSRC_VALUE);
		regmap_write(cs->scpsys, SPM_CONN_DDR_EN_OFFSET,
			     SPM_CONN_DDR_EN_VALUE);
	}

	udelay(10);

	ret = readl_poll_timeout(cs->base + CONN_TOP_IP_VER, ip_ver,
				 ip_ver == CONN_TOP_IP_VER_EXPECTED,
				 1000, 200000);
	if (ret) {
		dev_err(cs->dev, "timed out waiting for version (got %#010x, expected %#010x)\n",
			ip_ver, CONN_TOP_IP_VER_EXPECTED);
		mtk_connsys_power_off(cs);
		return ret;
	}

	hw_id = readl(cs->base + CONN_MCU_HW_ID);
	fw_id = readl(cs->base + CONN_MCU_FW_ID);

	// EMI HW
	val = readl(cs->base + CONN_MCU_SW_IRQ);
	writel(val & ~CONN_MCU_EMI_CTRL_BIT, cs->base + CONN_MCU_SW_IRQ);

	val = readl(cs->base + CONN_TOP_TOPPOSE_RESTORE);
	writel(val | CONN_TOP_TOPPOSE_RESTORE_BIT,
	       cs->base + CONN_TOP_TOPPOSE_RESTORE);

	writel(0, cs->base + CONN_MCU_ENTRY_ADDR);
	writel(0, cs->base + CONN_MCU_BOOT_FLAG);
	wmb();

	reset_control_deassert(cs->rst_conn_mcu);
	cs->running = true;

	usleep_range(1000, 2000);
	dev_info(cs->dev, "connsys started\n");

	return 0;
}

static ssize_t mtk_connsys_write(struct file *filp, const char __user *buf,
				 size_t count, loff_t *ppos)
{
	struct miscdevice *misc = filp->private_data;
	struct mtk_connsys *cs = container_of(misc, struct mtk_connsys, misc);
	int ret;

	if (count == 0)
		return 0;

	if (count <= 5) {
		char kstop[5];

		if (!copy_from_user(kstop, buf, count) &&
		    !memcmp(kstop, "stop", 4)) {
			mutex_lock(&cs->lock);
			if (cs->running) {
				mtk_connsys_stop_cpu(cs);
				dev_info(cs->dev, "connsys halted\n");
			} else {
				dev_info(cs->dev, "connsys already halted\n");
			}
			mutex_unlock(&cs->lock);
			return count;
		}
	}

	if (count > cs->mem_size)
		return -E2BIG;

	if (mutex_lock_interruptible(&cs->lock))
		return -ERESTARTSYS;

	if (cs->running) {
		mtk_connsys_stop_cpu(cs);
		usleep_range(1000, 2000);
	}

	if (copy_from_user(cs->mem_virt, buf, count)) {
		mutex_unlock(&cs->lock);
		return -EFAULT;
	}

	wmb();

	ret = mtk_connsys_start(cs);
	if (ret) {
		mutex_unlock(&cs->lock);
		return ret;
	}

	cs->loaded_size = count;
	mutex_unlock(&cs->lock);
	return count;
}

static ssize_t mtk_connsys_read(struct file *filp, char __user *buf,
				size_t count, loff_t *ppos)
{
	struct miscdevice *misc = filp->private_data;
	struct mtk_connsys *cs = container_of(misc, struct mtk_connsys, misc);
	u32 pc = 0;
	char kbuf[1024];
	bool running;
	size_t size;
	int len;

	mutex_lock(&cs->lock);
	running = cs->running;
	size = cs->loaded_size;

	if (cs->powered) {
		pc = readl(cs->base + CONN_HIF_ON_CPUPCR);
	}
	mutex_unlock(&cs->lock);

	len = scnprintf(kbuf, sizeof(kbuf),
			"running=%d size=%zu pa=%pa mem_size=%pa pc=%#010x\n",
			running, size, &cs->mem_phys, &cs->mem_size, pc);

	return simple_read_from_buffer(buf, count, ppos, kbuf, len);
}

static const struct file_operations mtk_connsys_fops = {
	.owner = THIS_MODULE,
	.write = mtk_connsys_write,
	.read = mtk_connsys_read,
	.llseek = default_llseek,
};

static int mtk_connsys_get_reserved_mem(struct device *dev,
					phys_addr_t *base,
					resource_size_t *size)
{
	struct device_node *mem_np;
	struct reserved_mem *rmem;
	struct resource res;
	int ret;

	mem_np = of_parse_phandle(dev->of_node, "memory-region", 0);
	if (!mem_np)
		return dev_err_probe(dev, -ENODEV, "missing memory-region\n");

	rmem = of_reserved_mem_lookup(mem_np);
	if (rmem) {
		*base = rmem->base;
		*size = rmem->size;
		of_node_put(mem_np);
		return 0;
	}

	ret = of_address_to_resource(mem_np, 0, &res);
	of_node_put(mem_np);
	if (ret)
		return dev_err_probe(dev, ret, "failed to get memory-region\n");

	*base = res.start;
	*size = resource_size(&res);
	return 0;
}

static int mtk_connsys_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_connsys *cs;
	struct resource *res;
	int ret;

	cs = devm_kzalloc(dev, sizeof(*cs), GFP_KERNEL);
	if (!cs)
		return -ENOMEM;

	cs->dev = dev;
	mutex_init(&cs->lock);
	platform_set_drvdata(pdev, cs);

	cs->infracfg_ao = syscon_regmap_lookup_by_phandle(dev->of_node, "mediatek,infracfg");
	if (IS_ERR(cs->infracfg_ao))
		return dev_err_probe(dev, PTR_ERR(cs->infracfg_ao), "failed to get infracfg\n");

	cs->scpsys = syscon_regmap_lookup_by_phandle(dev->of_node, "mediatek,scpsys");
	if (IS_ERR(cs->scpsys))
		return dev_err_probe(dev, PTR_ERR(cs->scpsys), "failed to get scpsys\n");

	cs->rst_conn = devm_reset_control_get_exclusive(dev, "conn");
	if (IS_ERR(cs->rst_conn))
		return dev_err_probe(dev, PTR_ERR(cs->rst_conn),
				     "failed to get conn reset\n");

	cs->rst_conn_mcu = devm_reset_control_get_exclusive(dev, "conn_mcu");
	if (IS_ERR(cs->rst_conn_mcu))
		return dev_err_probe(dev, PTR_ERR(cs->rst_conn_mcu),
				     "failed to get conn_mcu reset\n");

	ret = mtk_connsys_get_reserved_mem(dev, &cs->mem_phys, &cs->mem_size);
	if (ret)
		return ret;

	if (cs->mem_phys & (SZ_16M - 1))
		return dev_err_probe(dev, -EINVAL,
				     "memory-region base %pa must be 16MB aligned\n",
				     &cs->mem_phys);

	cs->mem_virt = devm_memremap(dev, cs->mem_phys, cs->mem_size,
				     MEMREMAP_WC);
	if (IS_ERR(cs->mem_virt))
		return dev_err_probe(dev, PTR_ERR(cs->mem_virt),
				     "failed to memremap %pa\n", &cs->mem_phys);

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (res)
		cs->base = devm_ioremap_resource(dev, res);
	else
		cs->base = devm_ioremap(dev, CONNSYS_DEFAULT_PHYS,
					CONNSYS_DEFAULT_SIZE);
	if (IS_ERR_OR_NULL(cs->base))
		return dev_err_probe(dev,
				     IS_ERR(cs->base) ? PTR_ERR(cs->base) : -ENOMEM,
				     "failed to ioremap\n");

	ret = devm_pm_runtime_enable(dev);
	if (ret)
		return dev_err_probe(dev, ret, "failed to enable pm_runtime\n");

	cs->misc.minor = MISC_DYNAMIC_MINOR;
	cs->misc.name = "connsys";
	cs->misc.fops = &mtk_connsys_fops;
	cs->misc.parent = dev;
	cs->misc.mode = 0666;

	ret = misc_register(&cs->misc);
	if (ret)
		return dev_err_probe(dev, ret, "failed to register /dev/connsys\n");

	dev_info(dev, "/dev/connsys ready, dram=%pa size=%pa\n",
		 &cs->mem_phys, &cs->mem_size);
	return 0;
}

static void mtk_connsys_remove(struct platform_device *pdev)
{
	struct mtk_connsys *cs = platform_get_drvdata(pdev);

	mutex_lock(&cs->lock);
	mtk_connsys_power_off(cs);
	mutex_unlock(&cs->lock);

	misc_deregister(&cs->misc);
}

static const struct of_device_id mtk_connsys_of_ids[] = {
	{ .compatible = "mediatek,mt6768-connsys" },
	{ }
};
MODULE_DEVICE_TABLE(of, mtk_connsys_of_ids);

static struct platform_driver mtk_connsys_driver = {
	.probe = mtk_connsys_probe,
	.remove = mtk_connsys_remove,
	.driver = {
		.name = "mtk-connsys",
		.of_match_table = mtk_connsys_of_ids,
	},
};
module_platform_driver(mtk_connsys_driver);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("mt6768 connsys loader powered by sudo");
