#pragma once
#include "core/tokens.h"

namespace cup::settings {
// The preview uses a bundled wallpaper. Precompute the diffuse centre once
// and resample only the strip inside the moving outline.
class PreviewLens {
  public:
    void prepare(const ImageData& source, int width, int height);
    const ImageData& frosted() const { return frosted_; }
    const ImageData& liquid(Rect frame, float radius, float ear, float scale);

  private:
    ImageData detail_, diffuse_, frosted_, centre_, output_;
};
} // namespace cup::settings
