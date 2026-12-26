#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/lighting_2d_system.h"
#include "engine/ecs/registry.h"
#include "engine/renderer/effects/post_processor.h"

#include <vector>

#include <gtest/gtest.h>

TEST(LightingPostProcessTest, LightAttenuationEdgeCases) {
  using engine::renderer::effects::EvaluateLightAttenuation;

  // Center distance yields full attenuation
  EXPECT_FLOAT_EQ(EvaluateLightAttenuation(0.0f, 100.0f, 2.0f), 1.0f);

  // Midpoint with linear vs quadratic falloff
  EXPECT_NEAR(EvaluateLightAttenuation(50.0f, 100.0f, 1.0f), 0.5f, 1e-5f);
  EXPECT_NEAR(EvaluateLightAttenuation(50.0f, 100.0f, 2.0f), 0.25f, 1e-5f);

  // Beyond radius or non-positive radius yields zero
  EXPECT_FLOAT_EQ(EvaluateLightAttenuation(100.0f, 100.0f, 2.0f), 0.0f);
  EXPECT_FLOAT_EQ(EvaluateLightAttenuation(150.0f, 100.0f, 2.0f), 0.0f);
  EXPECT_FLOAT_EQ(EvaluateLightAttenuation(10.0f, 0.0f, 2.0f), 0.0f);
  EXPECT_FLOAT_EQ(EvaluateLightAttenuation(10.0f, -50.0f, 2.0f), 0.0f);
}

TEST(LightingPostProcessTest, EvaluateLightingAtPointAccumulatesAndClamps) {
  using engine::math::Vector2;
  using engine::renderer::draw2d::Color;
  using engine::renderer::effects::EvaluateLightingAtPoint;
  using engine::renderer::effects::PointLight2D;

  const Color ambient(0.1f, 0.2f, 0.3f, 1.0f);
  std::vector<PointLight2D> lights;

  // Ambient only
  const Color ambient_only = EvaluateLightingAtPoint({0.0f, 0.0f}, ambient, lights);
  EXPECT_FLOAT_EQ(ambient_only.r, 0.1f);
  EXPECT_FLOAT_EQ(ambient_only.g, 0.2f);
  EXPECT_FLOAT_EQ(ambient_only.b, 0.3f);
  EXPECT_FLOAT_EQ(ambient_only.a, 1.0f);

  // Single light at center
  PointLight2D warm;
  warm.position = {0.0f, 0.0f};
  warm.color = Color(0.8f, 0.4f, 0.2f, 1.0f);
  warm.radius = 100.0f;
  warm.intensity = 1.0f;
  warm.falloff = 1.0f;
  lights.push_back(warm);

  const Color single = EvaluateLightingAtPoint({50.0f, 0.0f}, ambient, lights);
  EXPECT_NEAR(single.r, 0.1f + 0.8f * 0.5f, 1e-5f);
  EXPECT_NEAR(single.g, 0.2f + 0.4f * 0.5f, 1e-5f);
  EXPECT_NEAR(single.b, 0.3f + 0.2f * 0.5f, 1e-5f);

  // Overlapping bright lights clamp RGB to 1.0
  PointLight2D bright = warm;
  bright.intensity = 2.0f;
  lights.push_back(bright);
  const Color clamped = EvaluateLightingAtPoint({0.0f, 0.0f}, ambient, lights);
  EXPECT_FLOAT_EQ(clamped.r, 1.0f);
  EXPECT_FLOAT_EQ(clamped.g, 1.0f);
  EXPECT_FLOAT_EQ(clamped.b, 0.9f);
}

TEST(LightingPostProcessTest, CollectLightsExtractsEnabledAndReusesBuffer) {
  using engine::ecs::CollectLights;
  using engine::ecs::PointLight2DComponent;
  using engine::ecs::Transform2DComponent;
  using engine::math::Vector2;
  using engine::renderer::draw2d::Color;
  using engine::renderer::effects::PointLight2D;

  engine::ecs::Registry reg;

  const auto enabled_ent = reg.CreateEntity();
  reg.AddComponent<Transform2DComponent>(enabled_ent, Vector2(100.0f, 200.0f));
  auto& l1 = reg.AddComponent<PointLight2DComponent>(enabled_ent);
  l1.offset = {15.0f, -10.0f};
  l1.color = Color::Cyan();
  l1.radius = 180.0f;
  l1.intensity = 1.3f;
  l1.falloff = 1.5f;
  l1.enabled = true;

  const auto disabled_ent = reg.CreateEntity();
  reg.AddComponent<Transform2DComponent>(disabled_ent, Vector2(300.0f, 400.0f));
  auto& l2 = reg.AddComponent<PointLight2DComponent>(disabled_ent);
  l2.enabled = false;

  const auto no_tf_ent = reg.CreateEntity();
  reg.AddComponent<PointLight2DComponent>(no_tf_ent);

  std::vector<PointLight2D> out_lights;
  out_lights.push_back(PointLight2D{});  // Stale entry should be cleared

  CollectLights(reg, &out_lights);
  ASSERT_EQ(out_lights.size(), 1u);
  EXPECT_FLOAT_EQ(out_lights[0].position.x, 115.0f);
  EXPECT_FLOAT_EQ(out_lights[0].position.y, 190.0f);
  EXPECT_FLOAT_EQ(out_lights[0].radius, 180.0f);
  EXPECT_FLOAT_EQ(out_lights[0].intensity, 1.3f);
  EXPECT_FLOAT_EQ(out_lights[0].falloff, 1.5f);

  // Null out-pointer is safe
  CollectLights(reg, nullptr);
}

TEST(LightingPostProcessTest, CollectLightsUsesWorldTransformForChildEntities) {
  using engine::ecs::CollectLights;
  using engine::ecs::Hierarchy;
  using engine::ecs::PointLight2DComponent;
  using engine::ecs::Transform2DComponent;
  using engine::ecs::TransformHierarchySystem;
  using engine::math::Vector2;
  using engine::renderer::effects::PointLight2D;

  engine::ecs::Registry reg;
  const auto parent = reg.CreateEntity();
  reg.AddComponent<Transform2DComponent>(parent, Vector2(400.0f, 300.0f));

  const auto child = reg.CreateEntity();
  reg.AddComponent<Transform2DComponent>(child, Vector2(24.0f, 18.0f));
  auto& light = reg.AddComponent<PointLight2DComponent>(child);
  light.offset = {2.0f, 4.0f};
  Hierarchy::SetParent(reg, child, parent, false);

  TransformHierarchySystem::Update(reg);

  std::vector<PointLight2D> out_lights;
  CollectLights(reg, &out_lights);
  ASSERT_EQ(out_lights.size(), 1u);
  EXPECT_FLOAT_EQ(out_lights[0].position.x, 426.0f);
  EXPECT_FLOAT_EQ(out_lights[0].position.y, 322.0f);
}

TEST(LightingPostProcessTest, PostProcessorPassManagementAndPresetDefaults) {
  using engine::renderer::effects::PostProcessEffect;
  using engine::renderer::effects::PostProcessor;

  PostProcessor pp;
  EXPECT_FALSE(pp.IsInitialized());
  EXPECT_EQ(pp.GetPassCount(), 0u);

  const std::size_t idx_vig = pp.AddPass(PostProcessEffect::kVignette);
  const std::size_t idx_bloom = pp.AddPass(PostProcessEffect::kBloom, "MyBloom");
  const std::size_t idx_crt = pp.AddPass(PostProcessEffect::kCrt);
  const std::size_t idx_ca = pp.AddPass(PostProcessEffect::kChromaticAberration);
  const std::size_t idx_fade = pp.AddPass(PostProcessEffect::kScreenFade);
  const std::size_t idx_grade = pp.AddPass(PostProcessEffect::kColorGrade);

  EXPECT_EQ(pp.GetPassCount(), 6u);
  EXPECT_EQ(pp.GetPass(idx_vig)->name, "Vignette");
  EXPECT_EQ(pp.GetPass(idx_bloom)->name, "MyBloom");

  EXPECT_FLOAT_EQ(pp.GetPass(idx_vig)->material->GetFloat("u_Intensity"), 0.45f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_vig)->material->GetFloat("u_Smoothness"), 0.45f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_bloom)->material->GetFloat("u_Threshold"), 0.65f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_bloom)->material->GetFloat("u_Intensity"), 0.75f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_bloom)->material->GetFloat("u_Spread"), 0.004f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_crt)->material->GetFloat("u_ScanlineIntensity"), 0.25f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_crt)->material->GetFloat("u_Curvature"), 0.10f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_ca)->material->GetFloat("u_Strength"), 0.004f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_fade)->material->GetFloat("u_Progress"), 0.0f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_grade)->material->GetFloat("u_Contrast"), 1.0f);
  EXPECT_FLOAT_EQ(pp.GetPass(idx_grade)->material->GetFloat("u_Saturation"), 1.0f);

  // Enable / disable and out-of-range safety
  EXPECT_TRUE(pp.IsPassEnabled(idx_crt));
  pp.SetPassEnabled(idx_crt, false);
  EXPECT_FALSE(pp.IsPassEnabled(idx_crt));
  EXPECT_FALSE(pp.IsPassEnabled(999u));
  EXPECT_EQ(pp.GetPass(999u), nullptr);
  pp.SetPassEnabled(999u, true);

  pp.ClearPasses();
  EXPECT_EQ(pp.GetPassCount(), 0u);
  pp.Shutdown();
}

TEST(LightingPostProcessTest, LightRenderer2DHeadlessDefaults) {
  engine::renderer::effects::LightRenderer2D lr;
  EXPECT_FALSE(lr.IsInitialized());
  EXPECT_FALSE(lr.Initialize(640, 360));
  EXPECT_EQ(lr.GetLightmapTexture(), nullptr);

  const engine::renderer::draw2d::Color custom_ambient(0.25f, 0.30f, 0.40f, 1.0f);
  lr.SetAmbientColor(custom_ambient);
  EXPECT_FLOAT_EQ(lr.GetAmbientColor().r, 0.25f);
  EXPECT_FLOAT_EQ(lr.GetAmbientColor().g, 0.30f);
  EXPECT_FLOAT_EQ(lr.GetAmbientColor().b, 0.40f);

  lr.Resize(800, 600);
  lr.Shutdown();
}

TEST(LightingPostProcessTest, PostProcessorViewportOverloadSafeWhenUninitialized) {
  engine::renderer::effects::PostProcessor pp;
  EXPECT_FALSE(pp.IsInitialized());
  pp.EndSceneAndPresent(80u, 45u, 960u, 540u);
  pp.EndSceneAndPresent(80u, 45u, 0u, 540u);
  pp.EndSceneAndPresent(960u, 540u);
  EXPECT_FALSE(pp.IsInitialized());
}
