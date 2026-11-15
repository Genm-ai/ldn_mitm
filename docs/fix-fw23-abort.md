# 开机 fatal abort 修复：系统版本 23.x（FW 23.5.0）

> 触发报告：`report_0000000010b69933.bin`（Atmosphère fatal error report，`AFE2`）
> 结论：**不是 ldn_mitm 自己的 bug**，是仓库 pin 的 `Atmosphere-libs` 太旧，认不出 FW 23.5.0，
> 启动时撞上 libstratosphere 的版本门禁 `AMS_ABORT_UNLESS`，整机会在开 LDN 之前就 fatal。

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
| lr | base + `0x1D554` | 返回进 `VAbortImpl` / `FatalErrorByResultForNx` |
| module_base | `0x5704C00000` | 模块加载基址 |
| afsr0 | `0x00010C01` | 被改写成 Atmosphère 版本：**1.12.1** |
| afsr1 | `0x17050000` | 被改写成系统版本：**23.5.0** |
| far | `0x8` | abort 写地址（`StdAbortMagicAddress`） |
| stack trace | 6 帧，偏移 `0x1D5C0 / 0x21D4C / 0x32868 / 0x3270C / 0x40034 / 0xC4` | 均在模块内 |
| report_identifier | `0x10B69933` | 约 14.6 s 系统 tick → **开机阶段**崩溃 |

`afsr0`/`afsr1` 这两个字段在 `CrashHandler` 里被**覆盖**（`ams_environment.os.horizon.cpp:78-79`），
不是真正的 AFSR，而是「Atmosphère 版本 / hos 版本」，编码为 `(major<<24)|(minor<<16)|(micro<<8)|rev`。

## 2. 根因

`Atmosphere-libs/libstratosphere/source/hos/hos_version_api.cpp`：

```c
constexpr u32 MaxMajor = (Version_Max >> 24) & 0xFF;   // 22
constexpr u32 MaxMinor = (Version_Max >> 16) & 0xFF;   // 1
const u32 major = (current >> 24) & 0xFF;              // 23
const u32 minor = (current >> 16) & 0xFF;              // 5
const bool is_safely_tryable_version =
    (current <= Version_Max) || (major == MaxMajor && minor <= MaxMinor);
AMS_ABORT_UNLESS(is_safely_tryable_version);           // 23 > 22 → abort，x0 = 0
```

而仓库 `.gitmodules` 里的 submodule 指针是：

```
82f1553c4c7e68364f7e630b1c68f2aee8681dee  "ams: add enum recognition for 22.1.0" (2026-04-07)
```

即 `Version_Max == 22.1.0`。上游在 `75c6889` 才加入 23.5.0 的识别：

| 提交 | 日期 | 内容 |
| --- | --- | --- |
| `82f1553` | 2026-04-07 | 识别 **22.1.0** ← 本仓库 pin 的 |
| `36a362f` | 2026-06-16 | 识别 22.5.0 |
| `cf48d23` | 2026-10-15 | 识别 23.0.1 |
| `75c6889` | 2026-11-10 | 识别 **23.5.0** |

这也解释了为什么报告里 `error_desc=0xFFE` 且 `x0=0`：release 构建下 `AMS_ABORT_UNLESS(expr)` 展开成
`AbortImpl("","","",0)`（断言文本被裁掉），最终走 `AbortWithValue(0)` —— 与 `R_ABORT_UNLESS` 失败不同，
后者会经 `FatalErrorByResultForNx` 把 **Result 放回 x0**。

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
- 没有改动 ldn_mitm 自身任何源码。

## 4. 不推荐的做法

如果暂时不能升级 submodule，可以在旧 libs 上改 `hos_version_api.cpp` 放行更高 major
（例如把判定改成 `major <= MaxMajor + 1`）。这会让 libstratosphere 在它并不认识的固件上跑，
IPC 结构/命令号可能与旧版不符；对 mitm sysmodule 来说风险很高，只应作为临时验证手段，不要发布。

## 5. 复现验证清单

升级后应看到：

1. 开机不再出现 `AFE2` fatal（`sdmc:/atmosphere/fatal_errors/` 无新 `report_*.bin`）；
2. `sdmc:/ldn_mitm.log` 里出现 `main` / `registered` 两行（说明已经走到 `Main()` 并注册了 mitm 服务）；
3. Tesla 覆盖层能读到版本号，`ldn_mitm` 的「启用」开关可用。
