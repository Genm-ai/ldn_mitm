# 开机 fatal abort 修复：系统版本 23.x（FW 23.5.0）

> 触发报告：`report_0000000010b69933.bin`（Atmosphère fatal error report，`AFE2`）
> 结论：**不是 ldn_mitm 自己的 bug**，是二进制里编进去的 `Atmosphere-libs` 版本门禁太旧，
> 认不出 FW 23.5.0，启动时撞上 libstratosphere 的 `AMS_ABORT_UNLESS`，整机会在开 LDN 之前就 fatal。
> （仓库 pin 的 submodule 更旧：1.11.1 / 22.1.0，所以**按仓库现状重新编译同样会崩**，必须升级后重编。）

## 1. 报告解码

`FatalErrorContext`（`Atmosphere-libs/libvapours/include/vapours/ams/ams_fatal_error_context.hpp`，`sizeof == 0x450`）：

| 字段 | 值 | 含义 |
| --- | --- | --- |
| magic | `AFE2` | Atmosphère fatal report |
| error_desc | `0x0FFE` | `StdAbortErrorDesc`：标准 abort（**不是**异常/数据中止） |
| program_id | `0x4200000000000010` | **ldn_mitm** 自己的 title id |
| gprs[27] / gprs[28] | `8` / `0xA55AF00DDEADCAFE` | 标准 abort 标记（`AbortWithValue`） |
| gprs[0] (x0) | `0` | 关键：**没有携带 Result**，所以不是某个 `R_ABORT_UNLESS(rc)` 失败 |
| pc | base + `0x1B5A4` | 停在 `AbortWithValue` 的 `str x28,[x27]` 上 |
| lr | base + `0x1D554` | 返回进 `VAbortImpl`（`x0=0` 走的正是这条，不是 `FatalErrorByResultForNx`） |
| module_base | `0x5704C00000` | 模块加载基址 |
| afsr0 | `0x00010C01` | 被改写成**构建该二进制所用**的 Atmosphère 版本：**1.12.1**（编译期常量） |
| afsr1 | `0x17050000` | 被改写成运行时的 hos 版本：**23.5.0** |
| far | `0x8` | abort 写地址（`StdAbortMagicAddress`） |
| stack trace | 6 帧，偏移 `0x1D5C0 / 0x21D4C / 0x32868 / 0x3270C / 0x40034 / 0xC4` | 均在模块内 |
| report_identifier | `0x10B69933` | 约 14.6 s 系统 tick → **开机阶段**崩溃 |

`afsr0`/`afsr1` 这两个字段在 `CrashHandler` 里被**覆盖**（`ams_environment.os.horizon.cpp:78-79`），
不是真正的 AFSR。两种编码不同，别混：

- `afsr0` = **编译期** `ATMOSPHERE_RELEASE_VERSION`（`GetVersion(major, minor, micro)`），
  编码 `(major<<16)|(minor<<8)|micro` —— 即「这个二进制是用哪套 Atmosphère-libs 编译的」，**不是**运行中的 AMS 版本；
- `afsr1` = 运行时 `hos::GetVersion()`，编码 `(major<<24)|(minor<<16)|(micro<<8)|rev`。

## 2. 根因

### 2.1 版本门禁

`Atmosphere-libs/libstratosphere/source/hos/hos_version_api.cpp`：

```c
constexpr u32 MaxMajor = (Version_Max >> 24) & 0xFF;   // 23
constexpr u32 MaxMinor = (Version_Max >> 16) & 0xFF;   // 0
const u32 major = (current >> 24) & 0xFF;              // 23
const u32 minor = (current >> 16) & 0xFF;              // 5
const bool is_safely_tryable_version =
    (current <= Version_Max) || (major == MaxMajor && minor <= MaxMinor);
AMS_ABORT_UNLESS(is_safely_tryable_version);           // 23.5.0 > 23.0.1 → abort，x0 = 0
```

### 2.2 从 `afsr0` 反推崩溃的是哪套 libs

`Version_Max` 来自 submodule 的编译期常量 `ATMOSPHERE_TARGET_FIRMWARE_MAX`。三者对应关系：

| AMS 发布版本 | Atmosphere-libs 提交 | `Version_Max`（Max FW） | 报告里的 afsr0 |
| --- | --- | --- | --- |
| 1.11.1 | `82f1553` ← **本仓库 pin** | 22.1.0 | `0x00010B01` |
| 1.12.1 | `cf48d23` | 23.0.1 | `0x00010C01` ← **本报告就是这个** |
| 1.12.2 | `75c6889` | **23.5.0** | `0x00010C02` |

所以报告里的 `0x00010C01` 说明：崩溃的这个 `ldn_mitm` 二进制是**用 AMS 1.12.1 的 libs 编译的**
（`Version_Max = 23.0.1`），而不是用仓库当前 pin（`82f1553`，那会是 `0x00010B01`）。
本仓库历史里 submodule 指针最后一次更新就是 `82f1553`（`a423420`，2026-04-07），之后没再动过；
这说明该二进制大概率来自 README 推荐的 GHA nightly，或某次手工 `--remote` 更新过 submodule 的构建。

**但这不影响结论**：22.1.0 和 23.0.1 都 `< 23.5.0`，走的是同一个门禁、同一条 abort。
换句话说，**直接按仓库 pin 重新编译也一样会崩**，必须更新 submodule 到认识 23.5.0 的提交。

上游时间线（`82f1553` 之后）：

| 提交 | 日期 | 内容 |
| --- | --- | --- |
| `82f1553` | 2026-04-07 | 识别 **22.1.0** ← 本仓库 pin 的 |
| `36a362f` | 2026-06-16 | 识别 22.5.0 |
| `cf48d23` | 2026-10-15 | 识别 23.0.1（AMS 1.12.1） |
| `75c6889` | 2026-11-10 | 识别 **23.5.0**（AMS 1.12.2） |

### 2.3 为什么是 `x0=0` 的 std abort

release 构建下 `AMS_ABORT_UNLESS(expr)` 展开成 `AbortImpl("","","",0)`（断言文本被裁掉），
最终走 `AbortWithValue(0)` —— 与 `R_ABORT_UNLESS` 失败不同，后者会经 `FatalErrorByResultForNx`
把 **Result 放回 x0**。所以 `x0=0` 直接排除了 `bsdInitialize` / `socketInitialize` /
`MountSdCard` / `RegisterMitmServer` 这些启动点，把范围锁死到断言型 abort。

崩溃点在 `__appInit` 第一行 `hos::InitializeForStratosphere()` →
`hos::InitializeVersionInternal()`（`init_libnx_shim.os.horizon.cpp:72`），
早于 `Main()`，所以连 `sdmc:/ldn_mitm.log` 的 `main` 都写不出来 —— 与现象完全一致。

## 3. 修复

```bash
git submodule update --init --recursive
git -C Atmosphere-libs checkout 75c688910baf76c0f5e62a3a7fe90bc0dc7f70a1
git add Atmosphere-libs
git commit -m "fix: support system version 23.x (fatal abort at boot on FW 23.5.0)"
make -j8
```

本仓库分支 `fix/fw-23.5.0` 已包含该提交：`9c5b3ec`。

兼容性检查（已验证）：

- `docs/atmosphere-libs-mitm-domain-id-collision.patch` 在 `75c6889` 上 `git apply --check` **仍可通过**；
- 版本门禁变为 `MaxMajor=23, MaxMinor=5`，`current=23.5.0 <= 23.5.0` → 放行；
- 没有改动 ldn_mitm 自身任何源码（只改了 `Makefile` 的构建前置检查，见 §4）；
- 编译依赖变新了：`libstratosphere` 1.12.2 需要 **libnx ≥ a13cd192**，见 §4；
- 不存在第二道版本门禁：`ams::CheckApiVersion()`（runtime < build 就 abort）在 ldn_mitm 里**没有被调用**
  （全仓只有 `ams_exosphere_api.hpp` 里的定义），所以用 1.12.2 的 libs 编译、跑在 1.12.1/1.12.2 的
  运行时上都不会因为「编译版本比运行版本新」而 abort。

> 注意：升级 submodule 后必须**重新编译**，直接换 submodule 而不重建 exefs.nsp 没有任何效果——
> `Version_Max` 是编译进二进制的常量。

## 4. 构建前置：libnx 必须 ≥ 2026-09-15（`a13cd192`）

升到 `75c6889` 后，`libstratosphere` 会引用**重命名后的 pgl API**
（`libstratosphere/source/pgl/pgl_remote_event_observer.hpp`）：

```c
R_RETURN(::pglEventObserverGetShellEvent(std::addressof(m_observer), std::addressof(ev)));
```

旧 libnx 里这个函数叫 `pglEventObserverGetProcessEvent`（v4.11.0 仍是旧名），
所以拿老 devkitPro 镜像（含 r29.2 / `20260219`）直接 `make`，会在**链接期**报
`undefined reference to pglEventObserverGetShellEvent` —— 光升 submodule 编不出来。

作者自己的 nightly 就是这么解决的（`.github/workflows/nightly.yml`）：

```yaml
container: devkitpro/devkita64:20260219        # r29.2 / gcc 15.2.0
- name: update Atmosphere-libs
  run: git -C Atmosphere-libs fetch --all && git -C Atmosphere-libs reset --hard origin/master
- name: Install libnx master (before building)
  run: |
    git clone https://github.com/switchbrew/libnx /tmp/libnx
    make -C /tmp/libnx -j8 PREFIX="ccache aarch64-none-elf-"
    make -C /tmp/libnx install
- name: Install switch-curl
  run: dkp-pacman -S --noconfirm --needed switch-curl
```

本仓库的 `Makefile` 现在会**在编译前**检查
`$DEVKITPRO/libnx/include/switch/services/pgl.h`，缺 `pglEventObserverGetShellEvent`
就直接报错并给出安装命令，不再等到链接期才炸。

手工装 libnx（宿主机，用 devkitA64 的 gcc）：

```bash
git clone https://github.com/switchbrew/libnx
make -C libnx -j8 PREFIX=aarch64-none-elf-
make -C libnx install
```

> 另外 `overlay` 链了 `switch-curl`（订阅/HTTPS），构建机没装会在 curl 头文件或链接处报错，
> `dkp-pacman -S switch-curl` 补上即可。

## 5. 不推荐的做法

如果暂时不能升级 submodule，可以在旧 libs 上改 `hos_version_api.cpp` 放行更高 major
（例如把判定改成 `major <= MaxMajor + 1`）。这会让 libstratosphere 在它并不认识的固件上跑，
IPC 结构/命令号可能与旧版不符；对 mitm sysmodule 来说风险很高，只应作为临时验证手段，不要发布。

## 6. 复现验证清单

升级后应看到：

1. 开机不再出现 `AFE2` fatal（`sdmc:/atmosphere/fatal_errors/` 无新 `report_*.bin`）；
2. `sdmc:/ldn_mitm.log` 里出现 `main` / `registered` 两行（说明已经走到 `Main()` 并注册了 mitm 服务）；
3. Tesla 覆盖层能读到版本号，`ldn_mitm` 的「启用」开关可用。
