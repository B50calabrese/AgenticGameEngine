#ifndef ENGINE_RENDERER_EFFECTS_POST_PROCESSOR_H_
#define ENGINE_RENDERER_EFFECTS_POST_PROCESSOR_H_

#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/hal/framebuffer.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::renderer::effects {

/**
 * @brief Built-in fullscreen post-processing shader presets.
 */
enum class PostProcessEffect {
  kVignette = 0,
  kBloom,
  kCrt,
  kChromaticAberration,
  kScreenFade,
  kColorGrade
};

/**
 * @brief Single configured pass in a PostProcessor effect chain.
 */
struct PostProcessPass {
  std::string name;
  std::shared_ptr<engine::renderer::draw2d::Material2D> material;
  bool enabled = true;
};

/**
 * @brief Ping-pong FBO post-processing pipeline applying an ordered sequence of
 * fullscreen shader passes before presenting to the target backbuffer.
 */
class PostProcessor {
 public:
  PostProcessor() = default;
  ~PostProcessor() = default;

  bool Initialize(std::uint32_t width, std::uint32_t height);
  void Resize(std::uint32_t width, std::uint32_t height);
  void Shutdown();

  std::size_t AddPass(PostProcessEffect effect, const std::string& name = "");
  std::size_t AddCustomPass(std::shared_ptr<engine::renderer::draw2d::Material2D> material,
                            const std::string& name = "Custom");

  void SetPassEnabled(std::size_t index, bool enabled);
  bool IsPassEnabled(std::size_t index) const;
  PostProcessPass* GetPass(std::size_t index);
  const PostProcessPass* GetPass(std::size_t index) const;
  std::size_t GetPassCount() const;
  void ClearPasses();

  /**
   * @brief Binds the internal scene render target so subsequent scene draws go offscreen.
   */
  void BeginScene();

  /**
   * @brief Runs all enabled passes across ping-pong FBOs and presents to FBO 0.
   */
  void EndSceneAndPresent(std::uint32_t target_width, std::uint32_t target_height);

  /**
   * @brief Runs all enabled passes across ping-pong FBOs and presents into the specified
   * backbuffer viewport rectangle, preserving ScaleMode letterboxing outside the viewport.
   */
  void EndSceneAndPresent(std::uint32_t target_x, std::uint32_t target_y,
                          std::uint32_t target_width, std::uint32_t target_height);

  bool IsInitialized() const;

  static std::shared_ptr<engine::renderer::draw2d::Material2D> CreateEffectMaterial(
      PostProcessEffect effect);

 private:
  std::shared_ptr<engine::renderer::hal::Framebuffer> ping_fbo_;
  std::shared_ptr<engine::renderer::hal::Framebuffer> pong_fbo_;
  std::vector<PostProcessPass> passes_;
  std::vector<std::size_t> active_indices_;
};

}  // namespace engine::renderer::effects

#endif  // ENGINE_RENDERER_EFFECTS_POST_PROCESSOR_H_
