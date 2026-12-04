#include "ArduinoPreview.h"
#include "PreviewHttp.h"
#include "PreviewPreferences.h"

void setup();
void loop();

namespace {
preview::http::Handler onRequest = nullptr;
int storedPalette = 0;
bool (*persistPalette)(int) = nullptr;
}

namespace preview {
int loadPalette() {
  return storedPalette;
}

bool savePalette(int palette) {
  return persistPalette(palette);
}

namespace http {
bool start(Handler handler) {
  onRequest = handler;
  return true;
}
void poll() {}
const char *lanAddress() { return ""; }
}  // namespace http
}  // namespace preview

#ifdef _WIN32
#define PREVIEW_EXPORT extern "C" __declspec(dllexport)
#else
#define PREVIEW_EXPORT extern "C"
#endif

PREVIEW_EXPORT void startPreview(int palette, bool (*save)(int)) {
  storedPalette = palette;
  persistPalette = save;
  preview::spiDelayEnabled = true;
  setup();
}

PREVIEW_EXPORT void stepPreview() {
  loop();
}

PREVIEW_EXPORT void pressPreviewBoot() {
  preview::bootPresses.fetch_add(1, std::memory_order_relaxed);
}

PREVIEW_EXPORT int requestPreview(const char *method, const char *path, uint32_t address,
                                  const char **body, const char **contentType) {
  const auto response = onRequest ? onRequest(method, path, address)
                                  : preview::http::Response{503, "Preview not ready"};
  *body = response.body;
  *contentType = response.contentType;
  return response.status;
}

PREVIEW_EXPORT void readPreview(uint8_t *rgba) {
  static preview::Pixels image{};
  static uint64_t revision = 0;
  preview::copyFrame(image, revision);
  for (const uint16_t pixel : image) {
    *rgba++ = ((pixel >> 11) & 31) * 255 / 31;
    *rgba++ = ((pixel >> 5) & 63) * 255 / 63;
    *rgba++ = (pixel & 31) * 255 / 31;
    *rgba++ = 255;
  }
}
