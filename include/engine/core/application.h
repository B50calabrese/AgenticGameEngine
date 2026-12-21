// @deprecated-forwarding-header
#ifndef ENGINE_CORE_APPLICATION_H_
#define ENGINE_CORE_APPLICATION_H_

#include "engine/app/application.h"

namespace engine::core {

using ScaleMode [[deprecated("Use engine::app::ScaleMode (removed in 0.3.0)")]] =
    engine::app::ScaleMode;
using ViewportRect [[deprecated("Use engine::app::ViewportRect (removed in 0.3.0)")]] =
    engine::app::ViewportRect;
using AppConfig [[deprecated("Use engine::app::AppConfig (removed in 0.3.0)")]] =
    engine::app::AppConfig;
using Application [[deprecated("Use engine::app::Application (removed in 0.3.0)")]] =
    engine::app::Application;

}  // namespace engine::core

#endif  // ENGINE_CORE_APPLICATION_H_
