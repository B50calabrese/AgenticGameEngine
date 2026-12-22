#ifndef ENGINE_RENDERER_RENDER25D_CAMERA_3D_H_
#define ENGINE_RENDERER_RENDER25D_CAMERA_3D_H_

#include "engine/math/math_utils.h"
#include "engine/math/matrix4.h"
#include "engine/math/vector3.h"

namespace engine::renderer::render25d {

/**
 * @brief Decoupled right-handed perspective camera for opt-in 2.5D rendering.
 *
 * Coordinate convention matches engine::math and OpenGL:
 * - +Y is world up, +X is right at yaw = 0, -Z is forward at yaw = 0 / pitch = 0.
 * - All angles are in **radians**.
 * - Positive yaw turns right toward +X; positive pitch looks up toward +Y.
 */
class Camera3D {
 public:
  static constexpr float kDefaultFovYRadians = engine::math::ToRadians(70.0f);
  static constexpr float kMaxPitchRadians = engine::math::ToRadians(89.0f);

  Camera3D() = default;
  Camera3D(const engine::math::Vector3& position, float yaw_radians = 0.0f,
           float pitch_radians = 0.0f, float fov_y_radians = kDefaultFovYRadians,
           float near_plane = 0.1f, float far_plane = 200.0f);

  void SetPosition(const engine::math::Vector3& position);
  void SetRotation(float yaw_radians, float pitch_radians);
  void Rotate(float delta_yaw_radians, float delta_pitch_radians);
  void SetPerspective(float fov_y_radians, float near_plane, float far_plane);

  const engine::math::Vector3& GetPosition() const {
    return position_;
  }
  float GetYaw() const {
    return yaw_;
  }
  float GetPitch() const {
    return pitch_;
  }
  float GetFovY() const {
    return fov_y_;
  }
  float GetNearPlane() const {
    return near_plane_;
  }
  float GetFarPlane() const {
    return far_plane_;
  }

  /**
   * @brief Returns unit forward look direction vector.
   */
  engine::math::Vector3 GetForward() const;

  /**
   * @brief Returns unit horizontal right vector perpendicular to world +Y.
   */
  engine::math::Vector3 GetRight() const;

  /**
   * @brief Returns unit camera up vector forming a right-handed orthonormal basis.
   */
  engine::math::Vector3 GetUp() const;

  /**
   * @brief Returns XZ-projected unit forward vector for grounded 2.5D walking.
   */
  engine::math::Vector3 GetFlatForward() const;

  /**
   * @brief Computes the right-handed view matrix.
   */
  engine::math::Matrix4 GetViewMatrix() const;

  /**
   * @brief Computes the perspective projection matrix for the given aspect ratio (width/height).
   */
  engine::math::Matrix4 GetProjectionMatrix(float aspect) const;

  /**
   * @brief Computes Projection * View for the given aspect ratio (width/height).
   */
  engine::math::Matrix4 GetViewProjectionMatrix(float aspect) const;

 private:
  engine::math::Vector3 position_{0.0f, 0.0f, 0.0f};
  float yaw_ = 0.0f;
  float pitch_ = 0.0f;
  float fov_y_ = kDefaultFovYRadians;
  float near_plane_ = 0.1f;
  float far_plane_ = 200.0f;
};

}  // namespace engine::renderer::render25d

#endif  // ENGINE_RENDERER_RENDER25D_CAMERA_3D_H_
