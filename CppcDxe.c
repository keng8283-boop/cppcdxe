#include <Uefi.h>
#include <Library/UefiDriverEntryPoint.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseLib.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/MpService.h>
#include <Guid/EventGroup.h>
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

VOID
EFIAPI
OnReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS                Status;
  EFI_ACPI_TABLE_PROTOCOL   *AcpiTableProtocol;
  EFI_MP_SERVICES_PROTOCOL  *MpServices;
  UINTN                     TableKey;

  gBS->CloseEvent (Event);

  // 1. 此时主板自检已100%完成，安全开启所有核心的 HWP
  EnableHwpOnCore (NULL);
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

  // 2. 安装包含 _CPC 的 SSDT 表到内存
  Status = gBS->LocateProtocol (
                  &gEfiAcpiTableProtocolGuid,
                  NULL,
                  (VOID **)&AcpiTableProtocol
                  );
  if (!EFI_ERROR (Status)) {
    AcpiTableProtocol->InstallAcpiTable (
                          AcpiTableProtocol,
                          (VOID *)AmlCode,
                          sizeof (AmlCode),
                          &TableKey
                          );
  }
}

EFI_STATUS
EFIAPI
CppcDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_EVENT  ReadyToBootEvent;

  // 入口仅注册 ReadyToBoot 回调，不执行任何硬件操作，绝对不会卡 POST
  return gBS->CreateEventEx (
                EVT_NOTIFY_SIGNAL,
                TPL_CALLBACK,
                OnReadyToBoot,
                NULL,
                &gEfiEventReadyToBootGuid,
                &ReadyToBootEvent
                );
}
