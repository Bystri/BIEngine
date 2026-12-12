#pragma once

#include "Trajectory.h"

namespace BIEngine {

class TrajectoryResourceLoader : public IResourceLoader {
public:
   String GetPattern() override { return "*.bitraj"; }
   bool UseRawFile() override { return false; }
   bool DiscardRawBufferAfterLoad() override { return true; }
   uint32_t GetLoadedResourceSize(char* rawBuffer, uint32_t rawSize) override { return 0; }
   bool LoadResource(char* rawBuffer, uint32_t rawSize, SharedPtr<ResHandle> handle) override;
};

} // namespace BIEngine
