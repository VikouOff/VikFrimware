#include <escher/theme/color_picker.h>
#include <escher/theme/highlight.h>
#include <escher/transparent_themed_image_view.h>
#include <ion.h>
#include <omg/memory.h>

namespace Escher {

void TransparentThemedImageView::drawRect(KDContext* ctx, KDRect rect) const {
  const Image* image = currentImage();

  /* It can happen that a TransparentThemedImageView does not hold a transparent
   * image. In that case, use the non-transparent image drawing method. */
  if (!image->hasTransparency()) {
    ThemedImageView::drawRect(ctx, rect);
    return;
  }

  assert(image != nullptr);
  assert(bounds().width() == image->width());
  assert(bounds().height() == image->height());

  int imageSize = image->width() * image->height();
  assert(imageSize <= k_maxTransparentImageSize);

  /* The pixel buffer is a concatenation of the pixel colors, which are encoded
   * on two bytes per pixel (the size of KDColor), and then the pixel
   * transparencies, which are encoded on 1 byte per pixel */
  constexpr int k_maxSizeOfPixelBuffer =
      k_maxTransparentImageSize * (sizeof(KDColor) + sizeof(uint8_t));
  /* Note: "/" is an integer division so k_maxSizeOfPixelBuffer must be an even
   * integer */
  static_assert(k_maxSizeOfPixelBuffer % sizeof(KDColor) == 0);
  KDColor pixelBuffer[k_maxSizeOfPixelBuffer / sizeof(KDColor)];

  int sizeOfColorBuffer = imageSize * sizeof(KDColor);
  int sizeOfPixelBuffer = imageSize * (sizeof(KDColor) + sizeof(uint8_t));

  // That's a VERY big buffer we're allocating on the stack
  assert(Ion::stackSafe());

  /* The transparencies are optional: the icon of an external app holds them
   * only if the app was made for a firmware that draws them. As that icon
   * cannot be trusted, anything that does not decompress to the colors alone
   * or to the colors followed by the transparencies is drawn as the
   * background. */
  int decompressedSize =
      image->compressedPixelData() == nullptr
          ? -1
          : OMG::Memory::DecompressAtMost(
                image->compressedPixelData(),
                reinterpret_cast<uint8_t*>(pixelBuffer),
                image->compressedPixelDataSize(), sizeOfPixelBuffer);
  if (decompressedSize == sizeOfColorBuffer) {
    // No transparencies: the colors are drawn as they are
    ctx->fillRectWithPixels(bounds(), pixelBuffer, nullptr);
    return;
  }
  if (decompressedSize != sizeOfPixelBuffer) {
    ctx->fillRect(bounds(), ColorPicker::Resolve(m_backgroundColor));
    return;
  }

  uint8_t* mask =
      reinterpret_cast<uint8_t*>(pixelBuffer) + sizeof(KDColor) * imageSize;
  blendInPlace(ctx, pixelBuffer, mask);

  ctx->fillRectWithPixels(bounds(), pixelBuffer, nullptr);
}

void TransparentThemedImageView::blendInPlace(KDContext* ctx,
                                              KDColor* colorBuffer,
                                              uint8_t* alphaBuffer) const {
  const Image* image = currentImage();
  assert(image);
  KDColor backgroundColor = ColorPicker::Resolve(m_backgroundColor);
  KDColor row[k_maxImageWidth];
  assert(!m_blendsOverScreen || image->width() <= k_maxImageWidth);
  for (int y = 0; y < image->height(); y++) {
    if (m_blendsOverScreen) {
      ctx->getPixels(KDRect(0, y, image->width(), 1), row);
    }
    for (int x = 0; x < image->width(); x++) {
      int position = x + y * image->width();
      colorBuffer[position] = KDColor::Blend(
          colorBuffer[position], m_blendsOverScreen ? row[x] : backgroundColor,
          alphaBuffer[position]);
    }
  }
}

void TransparentThemedImageView::setHighlighted(bool highlighted) {
  setBackgroundColor(Highlight(k_defaultBackground, highlighted));
  ThemedImageView::setHighlighted(highlighted);
}

}  // namespace Escher
