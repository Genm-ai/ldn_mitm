KIPS := ldn_mitm
NROS := ldnmitm_config

SUBFOLDERS := Atmosphere-libs/libstratosphere $(KIPS) $(NROS) overlay

OUTDIR		:=	out
SD_ROOT     :=  $(OUTDIR)/sd
NRO_DIR     :=  $(SD_ROOT)/switch/ldnmitm_config
TITLE_DIR   :=  $(SD_ROOT)/atmosphere/contents/4200000000000010
OVERLAY_DIR :=  $(SD_ROOT)/switch/.overlays

ATMOSPHERE_PATCH := docs/atmosphere-libs-mitm-domain-id-collision.patch

# libstratosphere miscompiles under gcc >= 16 (the console wedges when an LDN
# session ends). Build with devkitA64 r29.2 / gcc 15.2.0.
# `make test` only runs the host-side overlay tests, so it skips this check.
TEST_ONLY := $(filter test,$(MAKECMDGOALS))

ifndef TEST_ONLY
GCC_PREFIX := $(if $(PREFIX),$(PREFIX),aarch64-none-elf-)
GCC_MAJOR := $(shell ($(GCC_PREFIX)gcc -dumpversion 2>/dev/null || $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc -dumpversion 2>/dev/null) | cut -d. -f1)
ifeq ($(shell test "$(GCC_MAJOR)" -ge 16 2>/dev/null && echo yes),yes)
$(warning ==========================================================)
$(warning gcc $(GCC_MAJOR) detected. libstratosphere miscompiles with)
$(warning gcc >= 16 - LDN sessions freeze the console when they end.)
$(warning Use devkitA64 r29.2 / gcc 15.2.0.)
$(warning ==========================================================)
endif

# libstratosphere 1.12.3 (FW 23.6.0; the pgl rename landed in 1.12.2) calls the renamed pgl API
# pglEventObserverGetShellEvent, which only exists in libnx >= a13cd192
# (2026-09-15). Every devkitPro image/package built before that ships the
# old pglEventObserverGetProcessEvent, so the build would die with
# "undefined reference to pglEventObserverGetShellEvent" only at link time.
# Fail fast with the fix instead. Skipped for `make clean` (no toolchain).
ifneq ($(strip $(MAKECMDGOALS)),clean)
LIBNX_PGL_H := $(subst \,/,$(strip $(DEVKITPRO)))/libnx/include/switch/services/pgl.h
ifneq ($(strip $(DEVKITPRO)),)
ifneq ($(wildcard $(LIBNX_PGL_H)),)
ifeq ($(shell grep -q pglEventObserverGetShellEvent "$(LIBNX_PGL_H)" 2>/dev/null && echo yes),)
$(error libnx is too old for Atmosphere-libs 1.12.3: $(LIBNX_PGL_H) has no pglEventObserverGetShellEvent. Install libnx master (>= a13cd192, 2026-09-15) before building: git clone https://github.com/switchbrew/libnx && make -C libnx -j8 PREFIX="$(GCC_PREFIX)" && make -C libnx install)
endif
endif
endif
endif
endif

all: PACK

#---------------------------------------------------------------------------------
# Host-side unit tests (overlay/tests). Needs an ordinary C++ compiler, not
# devkitPro, so this works on a build machine without the Switch toolchain.
#---------------------------------------------------------------------------------
test:
	$(MAKE) -C overlay test

clean: $(SUBFOLDERS)
	@ rm -rf $(OUTDIR)

$(SUBFOLDERS):
	$(MAKE) -C $@ $(MAKECMDGOALS)

atmosphere-patch:
	@ if git -C Atmosphere-libs apply --check -R ../$(ATMOSPHERE_PATCH) 2>/dev/null; then \
		echo "Atmosphere-libs patch already applied"; \
	else \
		echo "Applying $(ATMOSPHERE_PATCH)"; \
		git -C Atmosphere-libs apply ../$(ATMOSPHERE_PATCH); \
	fi

ifeq (,$(filter clean,$(MAKECMDGOALS)))
Atmosphere-libs/libstratosphere: atmosphere-patch
endif

$(KIPS): Atmosphere-libs/libstratosphere

#---------------------------------------------------------------------------------
PACK: $(SUBFOLDERS)
	@ mkdir -p $(NRO_DIR)
	@ mkdir -p $(TITLE_DIR)/flags
	@ mkdir -p $(OVERLAY_DIR)
	@ mkdir -p $(SD_ROOT)/config/ldn_mitm
	@ cp ldnmitm_config/ldnmitm_config.nro $(NRO_DIR)/ldnmitm_config.nro
	@ cp ldn_mitm/ldn_mitm.nsp $(TITLE_DIR)/exefs.nsp
	@ cp overlay/overlay.ovl $(OVERLAY_DIR)/ldn_mitm.ovl
	@ cp ldn_mitm/res/toolbox.json $(TITLE_DIR)/toolbox.json
	@ touch $(TITLE_DIR)/flags/boot2.flag
	@ cp config/ldn_mitm/relay.cfg $(SD_ROOT)/config/ldn_mitm/relay.cfg
	@ mkdir -p $(SD_ROOT)/config/nx-ovlloader
	@ printf '\000\000\200\000\000\000\000\000' > $(SD_ROOT)/config/nx-ovlloader/heap_size.bin
	@ echo "预置订阅缓存(chinese_db.json;运行时经 https://v6.gh-proxy.org/ 加速镜像刷新;服务器列表只读 relay.cfg,不预置 servers.json)"
	@ (curl -fsSL --max-time 60 https://raw.githubusercontent.com/jieluojun/LanPlayMonitor/refs/heads/main/chinese_db.json -o $(SD_ROOT)/config/ldn_mitm/chinese_db.json.tmp && mv $(SD_ROOT)/config/ldn_mitm/chinese_db.json.tmp $(SD_ROOT)/config/ldn_mitm/chinese_db.json) || (rm -f $(SD_ROOT)/config/ldn_mitm/chinese_db.json.tmp; echo "warn: chinese_db.json 预置失败")
	@ ls -la $(SD_ROOT)/config/ldn_mitm/
	@ (test -s $(SD_ROOT)/config/ldn_mitm/chinese_db.json) || echo "::warning::chinese_db.json 预置失败——请检查构建日志 curl 输出;即使缺失,在线/房间数字仍可工作(标题将显示标题ID)"
#---------------------------------------------------------------------------------

.PHONY: all clean PACK atmosphere-patch $(SUBFOLDERS)
