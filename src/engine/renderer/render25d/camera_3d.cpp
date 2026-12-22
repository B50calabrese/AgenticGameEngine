#include "engine/renderer/render25d/camera_3d.h"

#include <algorithm>
#include <cmath>

namespace engine::renderer::render25d {

namespace {

bool IsFiniteVec3(const engine::math::Vector3& v) {
  return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace

Camera3D::Camera3D(const engine::math::Vector3& position, float yaw_radians, float pitch_radians,
                   float fov_y_radians, float near_plane, float far_plane) {
  SetPosition(position);
  SetRotation(yaw_radians, pitch_radians);
  SetPerspective(fov_y_radians, near_plane, far_plane);
}

void Camera3D::SetPosition(const engine::math::Vector3& position) {
  if (!IsFiniteVec3(position)) {
    return;
  }
  position_ = position;
}

void Camera3D::SetRotation(float yaw_radians, float pitch_radians) {
  if (std::isfinite(yaw_radians)) {
    yaw_ = yaw_radians;
  }
  if (std::isfinite(pitch_radians)) {
    pitch_ = engine::math::Clamp(pitch_radians, -kMaxPitchRadians, kMaxPitchRadians);
  }
}

void Camera3D::Rotate(float delta_yaw_radians, float delta_pitch_radians) {
  if (std::isfinite(delta_yaw_radians)) {
    yaw_ += delta_yaw_radians;
  }
  if (std::isfinite(delta_pitch_radians)) {
    pitch_ = engine::math::Clamp(pitch_ + delta_pitch_radians, -kMaxPitchRadians, kMaxPitchRadians);
  }
}

void Camera3D::SetPerspective(float fov_y_radians, float near_plane, float far_plane) {
  constexpr float kMinFov = engine::math::ToRadians(1.0f);
  constexpr float kMaxFov = engine::math::ToRadians(179.0f);
  if (std::isfinite(fov_y_radians)) {
    fov_y_ = engine::math::Clamp(fov_y_radians, kMinFov, kMaxFov);
  }
  if (std::isfinite(near_plane)) {
    near_plane_ = std::max(near_plane, 0.001f);
  }
  if (std::isfinite(far_plane)) {
    far_plane_ = std::max(far_plane, near_plane_ + 0.01f);
  } else {
    far_plane_ = std::max(far_plane_, near_plane_ + 0.01f);
  }
}

engine::math::Vector3 Camera3D::GetForward() const {
  const float cos_pitch = std::cos(pitch_);
  return engine::math::Vector3(std::sin(yaw_) * cos_pitch, std::sin(pitch_),
                               -std::cos(yaw_) * cos_pitch)
      .Normalized();
}

engine::math::Vector3 Camera3D::GetRight() const {
  return engine::math::Vector3(std::cos(yaw_), 0.0f, std::sin(yaw_)).Normalized();
}

engine::math::Vector3 Camera3D::GetUp() const {
  return GetRight().Cross(GetForward()).Normalized();
}

engine::math::Vector3 Camera3D::GetFlatForward() const {
  return engine::math::Vector3(std::sin(yaw_), 0.0f, -std::cos(yaw_)).Normalized();
}

engine::math::Matrix4 Camera3D::GetViewMatrix() const {
  const auto forward = GetForward();
  return engine::math::Matrix4::LookAt(position_, position_ + forward,
                                       engine::math::Vector3(0.0f, 1.0f, 0.0f));
}

engine::math::Matrix4 Camera3D::GetProjectionMatrix(float aspect) const {
  const float safe_aspect = (std::isfinite(aspect) && aspect > 1e-4f) ? aspect : 1.0f;
  return engine::math::Matrix4::Perspective(fov_y_, safe_aspect, near_plane_, far_plane_);
}

engine::math::Matrix4 Camera3D::GetViewProjectionMatrix(float aspect) const {
  return GetProjectionMatrix(aspect) * GetViewMatrix();
}

}  // namespace engine::renderer::render25d
