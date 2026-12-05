// SPDX-License-Identifier: GPL-3.0-only
#include "content_mount.h"
#include <rex/filesystem/devices/disc_image_device.h>
#include <rex/filesystem/devices/stfs_container_device.h>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace bo2zm::android {
void MountContent(rex::filesystem::VirtualFileSystem& vfs,int header,
                  std::span<const int> fragments,int update) {
  using rex::filesystem::Device;
  using rex::filesystem::DiscImageDevice;
  using rex::filesystem::StfsContainerDevice;

  const bool iso = fragments.empty();
  std::unique_ptr<Device> base;
  if (iso) {
    // The SAF descriptor remains owned by the native launch session. Reopen
    // that same read-only file through procfs so DiscImageDevice can mmap it.
    const auto path = std::filesystem::path("/proc/self/fd/" + std::to_string(header));
    auto image = std::make_unique<DiscImageDevice>("\\Device\\AndroidBO2Base", path);
    if (!image->Initialize())
      throw std::runtime_error("Read-only disc image (ISO) mount failed");
    base = std::move(image);
  } else {
    auto package = std::make_unique<StfsContainerDevice>("\\Device\\AndroidBO2Base","[saf-base]");
    if (!package->InitializeFromFileDescriptors(header,fragments))
      throw std::runtime_error("Read-only game descriptor mount failed");
    if (package->header().metadata.execution_info.title_id != 0x415608C3)
      throw std::runtime_error("Game package title ID is not Black Ops II");
    base = std::move(package);
  }

  auto patch = std::make_unique<StfsContainerDevice>("\\Device\\AndroidBO2Update","[saf-update]");
  if (!patch->InitializeFromFileDescriptors(update,{}))
    throw std::runtime_error("Read-only update descriptor mount failed");
  if (patch->header().metadata.execution_info.title_id != 0x415608C3)
    throw std::runtime_error("Update package title ID is not Black Ops II");
  if (!iso) {
    auto* package = static_cast<StfsContainerDevice*>(base.get());
    if (package->header().metadata.execution_info.media_id != patch->header().metadata.execution_info.media_id)
      throw std::runtime_error("Game/update media IDs differ");
  }

  if(!vfs.RegisterDevice(std::move(base)))throw std::runtime_error("Game device registration failed");
  if(!vfs.RegisterDevice(std::move(patch))) {
    vfs.UnregisterDevice("\\Device\\AndroidBO2Base");
    throw std::runtime_error("Update device registration failed");
  }
  for(const auto& [alias,target]:{
      std::pair{"game:","\\Device\\AndroidBO2Base"},
      std::pair{"d:","\\Device\\AndroidBO2Base"},
      std::pair{"update:","\\Device\\AndroidBO2Update"},
      std::pair{"\\Device\\Harddisk0\\Partition1","\\Device\\AndroidBO2Base"},
      std::pair{"\\Device\\Harddisk0\\PartitionUpdate","\\Device\\AndroidBO2Update"}}) {
    vfs.UnregisterSymbolicLink(alias);vfs.RegisterSymbolicLink(alias,target);
  }
}
}
