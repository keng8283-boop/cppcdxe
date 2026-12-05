# ASRock Rack C422 WS/IPMI 原生 HWP + CPPC 激活驱动 (CppcDxe)

本仓库用于构建一个极简的 UEFI DXE 驱动程序（`CppcDxe.ffs`），专为 **ASRock Rack C422 WS/IPMI** 主板（及同类缺失 ACPI `_CPC` 表或未激活 `IA32_PM_ENABLE` 的 C422/X299 平台）设计，在 Windows 10/11 及 Windows Server 2022/2025 下实现完整的硬件级动态调频（Intel Speed Shift / HWP + ACPI CPPC）。

---

## 核心功能与机制

1. **零 POST 冲突的延迟注入 (`ReadyToBoot`)**
   * 驱动在 DXE 阶段仅注册 `gEfiEventReadyToBootGuid` 回调，完全避开主板早期硬件与多核初始化流程（杜绝卡 POST 代码 `29` 等异常）。
   * 仅在 BIOS 自检 100% 完成、即将把控制权移交操作系统前瞬间执行。
2. **全核心硬件级激活 Intel HWP (`MSR 0x770`)**
   * 通过 `EFI_MP_SERVICES_PROTOCOL` 自动探测当前系统所有在线逻辑核心（BSP + 所有 APs），统一将 `IA32_PM_ENABLE` (`0x770`) 置为 `1`。
3. **注入完整 ACPI 6.2 `_CPC` 协作处理器性能控制表**
   * 动态挂载包含 23 项完整寄存器映射的 `SSDT-CPPC` 表，直接指向 `IA32_HWP_CAPABILITIES` (`0x771`) 与 `IA32_HWP_REQUEST` (`0x774`)，消除 Windows 事件查看器中的 `Kernel-Processor-Power` 事件 ID 54 报错。

---

## 跨 CPU 通用兼容性说明

当前编译出的 `CppcDxe.ffs` 已预设覆盖 **56 个逻辑线程**（`\_SB.SCK0.CP00` ~ `CP37`），且所有最高/最低/当前性能边界均通过硬件 MSR 动态读取。因此**同一份 `CppcDxe.ffs` 可无缝兼容整个 Intel Xeon W-2100 / W-2200 系列**，更换 CPU 时**无需重新编译或刷写 BIOS**：

| 处理器型号 | 核心 / 线程 | 基准 / 最高睿频 | 是否免改直接通用 | 备注 |
| :--- | :--- | :--- | :--- | :--- |
| **Xeon W-2295** | 18C / 36T | 3.00 / 4.60 GHz | ✅ **完美通用** | 自动激活全部 36 线程，多余节点自动屏蔽 |
| **Xeon W-2275** | 14C / 28T | 3.30 / 4.80 GHz | ✅ **完美通用** | 标称基准主频精确匹配 (`3300 MHz`) |
| **Xeon W-2265** | 12C / 24T | 3.50 / 4.80 GHz | ✅ **完美通用** | 自动识别 4.80 GHz 单核睿频上限 |
| **Xeon W-2255** | 10C / 20T | 3.70 / 4.70 GHz | ✅ **完美通用** | 免修改直接开机生效 |
| **Xeon W-2245** | 8C / 16T | 3.90 / 4.70 GHz | ✅ **完美通用** | 免修改直接开机生效 |
| **Xeon W-2235** | 6C / 12T | 3.80 / 4.60 GHz | ✅ **完美通用** | 免修改直接开机生效 |
| **Xeon W-2100 系列** | 最高 18C / 36T | 视具体型号而定 | ✅ **完美通用** | 架构寄存器定义完全一致 |

---

## 日后升级官方新版 BIOS 的复用步骤

当华擎发布新版官方 BIOS 时，只需 2 分钟即可将本驱动无损移植过去：

1. **前置准备**：
   * 准备好从本仓库 Actions 下载并备份的 **`CppcDxe.ffs`**。
   * 使用 **UEFITool 0.28.0**（请使用经典版 0.28.0，勿用 NE 版）打开新版官方 BIOS 文件。
2. **插入驱动模块**：
   * 依次展开：`BIOS region` -> 体积最大的主 `Firmware Volume`（包含大量 `DXE driver` 的卷）。
   * 滚动到该列表底部，找到**最后一个 `DXE driver`**（不要选最末尾的 `Volume free space`）。
   * 右键点击它 -> 选择 **`Insert after...`** -> 选中 **`CppcDxe.ffs`**。
3. **完整性校验**：
   * 展开新插入的条目 `8A4E9B12-3C5D-4F7A-9E1B-2D4C6E8A0B1F`，确认内部完整显示以下 3 项且无任何 `Unknown section`：
     * `DXE dependency section`
     * `PE32 image section`
     * `User interface section` (`CppcDxe`)
4. **保存与刷写**：
   * 点击 `File -> Save image file...` 保存修改后的固件。
   * 断电并通过编程器或主板支持的刷写方式写入 SPI BIOS 芯片。

---

## 系统内验证与调优建议

* **验证硬件 HWP 状态**：打开 **AIDA64** -> `主板` -> `CPUID`，确认 **Hardware P-States (HWP)** 显示为 **“支持，已启用”**。
* **验证事件日志**：打开 Windows **事件查看器** -> `Windows 日志` -> `系统`，确认无 `Kernel-Processor-Power`（事件 ID 54）警告或错误。
* **解锁电源计划睿频精细控制（可选）**：
  在管理员 PowerShell 中运行以下命令，即可在电源选项“处理器电源管理”中显示“处理器性能提升模式”（推荐设为 **高效积极 / Efficient Aggressive**）：
  ```powershell
  powercfg -attributes SUB_PROCESSOR PERFBOOSTMODE -ATTRIB_HIDE
  ```
