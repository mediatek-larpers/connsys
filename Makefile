obj-m += mtk-connsys.o

KDIR ?= $(CURDIR)/../linux
ARCH ?= arm64
LLVM ?= 1

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=$(ARCH) LLVM=$(LLVM) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=$(ARCH) LLVM=$(LLVM) clean
