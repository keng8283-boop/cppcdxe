#include <Uefi.h>
#include <Library/UefiDriverEntryPoint.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseLib.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/MpService.h>
#include "SSDT-CPPC.hex"

#define MSR_IA32_PM_ENABLE  0x770

VOID
EFIAPI
EnableHwpOnCore (
  IN OUT VOID  *Buffer
  )
{
  if ((AsmReadMsr64 (MSR_IA32_PM_ENABLE) & BIT0) == 0) {
    AsmWriteMsr64 (MSR_IA32_PM_ENABLE, 1);
  }
}

EFI_STATUS
EFIAPI
CppcDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                Status;
  EFI_ACPI_TABLE_PROTOCOL   *AcpiTableProtocol;
  EFI_MP_SERVICES_PROTOCOL  *MpServices;
  UINTN                     TableKey;

  // 1. 主核心 (BSP) 开启 HWP
  EnableHwpOnCore (NULL);

  // 2. 唤醒所有其余逻辑核心 (APs) 同步开启 HWP
  Status = gBS->LocateProtocol (
                  &gEfiMpServiceProtocolGuid,
                  NULL,
                  (VOID **)&MpServices
                  );
  if (!EFI_ERROR (Status)) {
    MpServices->StartupAllAPs (
                  MpServices,
                  EnableHwpOnCore,
                  FALSE,
                  NULL,
                  0,
                  NULL,
                  NULL
                  );
  }

  // 3. 安装包含 _CPC 的 SSDT 表
  Status = gBS->LocateProtocol (
                  &gEfiAcpiTableProtocolGuid,
                  NULL,
                  (VOID **)&AcpiTableProtocol
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AcpiTableProtocol->InstallAcpiTable (
                                AcpiTableProtocol,
                                (VOID *)AmlCode,
                                sizeof (AmlCode),
                                &TableKey
                                );

  return Status;
}
