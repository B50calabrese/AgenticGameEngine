// @deprecated-forwarding-header
#ifndef ENGINE_RENDERER_TEXTURE_H_
#define ENGINE_RENDERER_TEXTURE_H_

#include "engine/renderer/hal/texture.h"

namespace engine::renderer {

using TextureFormat [[deprecated("Use engine::renderer::hal::TextureFormat (removed in 0.3.0)")]] =
    engine::renderer::hal::TextureFormat;
using TextureFilter [[deprecated("Use engine::renderer::hal::TextureFilter (removed in 0.3.0)")]] =
    engine::renderer::hal::TextureFilter;
using TextureWrap [[deprecated("Use engine::renderer::hal::TextureWrap (removed in 0.3.0)")]] =
    engine::renderer::hal::TextureWrap;
using TextureSpecification
    [[deprecated("Use engine::renderer::hal::TextureSpecification (removed in 0.3.0)")]] =
        engine::renderer::hal::TextureSpecification;
using Texture2D [[deprecated("Use engine::renderer::hal::Texture2D (removed in 0.3.0)")]] =
    engine::renderer::hal::Texture2D;

}  // namespace engine::renderer

#endif  // ENGINE_RENDERER_TEXTURE_H_
