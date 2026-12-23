// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace pdf_view_utils {

struct DevicePolicy {
  int default_zoom_index;
  int max_zoom_index;
  bool keep_preview_cache;
  bool keep_tile_cache;
  unsigned int mupdf_store_bytes;
};

static const int kMaxZoomIndex = 6;

struct PreviewLayout {
  int x;
  int y;
  int width;
  int height;
};

struct NormalizedRect {
  float left;
  float top;
  float width;
  float height;
};

struct NormalizedPoint {
  float x;
  float y;
};

int ClampZoomIndex(int zoom_index);
int ClampZoomIndexForDevice(int zoom_index, bool is_new_3ds);
int ClampInteractiveZoomIndexForDevice(int zoom_index, bool is_new_3ds);
int DefaultZoomIndex();
DevicePolicy GetDevicePolicy(bool is_new_3ds);
float ZoomForIndex(int zoom_index);
// CBZ zoom is relative to full-page fit. The first two tiers are internal
// decode fallbacks, not user-selectable zoom levels. Keep PDF presets intact.
static constexpr int kMangaFitZoomIndex = 2;
static constexpr int kMangaQualityZoomIndex = 7; // 200% decode target
static constexpr int kMangaMaxZoomIndex = 12;
inline int ClampMangaZoomIndex(int index){
 return index<kMangaFitZoomIndex?kMangaFitZoomIndex:index>kMangaMaxZoomIndex?kMangaMaxZoomIndex:index;
}
inline float MangaZoomForIndex(int index){
 static constexpr float presets[] = {0.5f,0.75f,1.0f,1.1f,1.25f,1.5f,1.75f,2.0f,2.25f,2.5f,3.0f,3.5f,4.0f};
 return presets[index<0?0:index>kMangaMaxZoomIndex?kMangaMaxZoomIndex:index];
}
/// Largest safe existing zoom preset that does not crop the page width.
int MangaWidthZoomIndex(float page_width,float page_height,float screen_width,float screen_height);
inline int MangaDetailZoomIndex(int index,bool wide){
 int tier=ClampMangaZoomIndex(index);
 if(!wide)return tier;
 const float target=MangaZoomForIndex(tier)*2.0f;
 while(tier<kMangaMaxZoomIndex&&MangaZoomForIndex(tier)<target)++tier;
 return tier;
}

PreviewLayout ComputePreviewLayout(float page_width, float page_height,
                                   int preview_width, int preview_height);
PreviewLayout ComputePreviewLayoutInBounds(float page_width, float page_height,
                                           int bounds_x, int bounds_y,
                                           int bounds_width,
                                           int bounds_height);
NormalizedRect ComputeViewportRect(float page_width, float page_height,
                                   float zoom, float screen_width,
                                   float screen_height, float center_x,
                                   float center_y);
NormalizedPoint RecenterViewportFromPreview(const PreviewLayout &preview,
                                            const NormalizedRect &viewport,
                                            int touch_x, int touch_y);
bool TouchMovementExceedsThreshold(int prev_x, int prev_y, int next_x,
                                   int next_y, int min_delta);

// Grows a visible viewport into a larger raster region so panning crosses tile
// borders less often. `full_pixels` is the pixel count of the whole page at the
// render scale (including native density) and `pixel_budget` the most samples
// the region may hold. The result contains the viewport, keeps at least the
// historic 1.5x growth (clamped to the page) and is centred then clamped to the
// unit square.
NormalizedRect GrowViewportTileRegion(const NormalizedRect &viewport,
                                      double full_pixels, double pixel_budget,
                                      double min_scale = 1.5);

} // namespace pdf_view_utils
