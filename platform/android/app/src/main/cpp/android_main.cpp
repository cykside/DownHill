#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "hle/hle.h"
#include "runtime/runtime.h"

namespace {

constexpr const char *kTag = "DownHill";

struct AppState {
  android_app *app = nullptr;
  RcMemory *memory = nullptr;
  CpuContext cpu;
  HleSystem *hle = nullptr;
  bool window_ready = false;
  bool paused = false;
  bool focused = false;
  uint32_t frame_index = 0;
};

void LogInfo(const char *message) {
  __android_log_write(ANDROID_LOG_INFO, kTag, message);
}

void LogInfoFormat(const char *format, int value) {
  char buffer[192];
  snprintf(buffer, sizeof(buffer), format, value);
  __android_log_write(ANDROID_LOG_INFO, kTag, buffer);
}

void RenderClearFrame(AppState *state) {
  ANativeWindow *window = state->app->window;
  if (window == nullptr)
    return;

  ANativeWindow_Buffer buffer;
  if (ANativeWindow_lock(window, &buffer, nullptr) != 0)
    return;

  const uint32_t frame = state->frame_index++;
  uint8_t *base = static_cast<uint8_t *>(buffer.bits);
  for (int32_t y = 0; y < buffer.height; ++y) {
    uint8_t *row = base + static_cast<size_t>(y) * buffer.stride * 4u;
    for (int32_t x = 0; x < buffer.width; ++x) {
      uint8_t *pixel = row + static_cast<size_t>(x) * 4u;
      pixel[0] = static_cast<uint8_t>((x + frame) & 0xFF);           // R
      pixel[1] = static_cast<uint8_t>((y + frame * 2u) & 0xFF);      // G
      pixel[2] = static_cast<uint8_t>((x + y + frame * 3u) & 0xFF);  // B
      pixel[3] = 0xFF;
    }
  }
  ANativeWindow_unlockAndPost(window);
}

void HandleCommand(android_app *app, int32_t command) {
  AppState *state = static_cast<AppState *>(app->userData);
  switch (command) {
    case APP_CMD_INIT_WINDOW:
      if (app->window != nullptr) {
        ANativeWindow_setBuffersGeometry(app->window, 0, 0,
                                         WINDOW_FORMAT_RGBA_8888);
        state->window_ready = true;
        LogInfo("window created");
      }
      break;
    case APP_CMD_TERM_WINDOW:
      state->window_ready = false;
      LogInfo("window destroyed");
      break;
    case APP_CMD_GAINED_FOCUS:
      state->focused = true;
      LogInfo("focus gained");
      break;
    case APP_CMD_LOST_FOCUS:
      state->focused = false;
      LogInfo("focus lost");
      break;
    case APP_CMD_PAUSE:
      state->paused = true;
      LogInfo("paused");
      break;
    case APP_CMD_RESUME:
      state->paused = false;
      LogInfo("resumed");
      break;
    case APP_CMD_CONFIG_CHANGED:
      LogInfo("configuration changed");
      break;
    case APP_CMD_LOW_MEMORY:
      LogInfo("low memory");
      break;
    case APP_CMD_DESTROY:
      LogInfo("destroy requested");
      break;
    default:
      break;
  }
}

int32_t HandleInput(android_app *app, AInputEvent *event) {
  AppState *state = static_cast<AppState *>(app->userData);
  (void)state;
  const int32_t type = AInputEvent_getType(event);
  if (type == AINPUT_EVENT_TYPE_KEY) {
    const int32_t key = AKeyEvent_getKeyCode(event);
    const int32_t action = AKeyEvent_getAction(event);
    if (action == AKEY_EVENT_ACTION_DOWN) {
      LogInfoFormat("key down: %d", key);
    }
    return 1;
  }
  if (type == AINPUT_EVENT_TYPE_MOTION) {
    const int32_t action = AMotionEvent_getAction(event);
    const int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
    if (masked == AMOTION_EVENT_ACTION_DOWN ||
        masked == AMOTION_EVENT_ACTION_UP ||
        masked == AMOTION_EVENT_ACTION_POINTER_DOWN ||
        masked == AMOTION_EVENT_ACTION_POINTER_UP) {
      LogInfoFormat("touch action: %d", masked);
    }
    return 1;
  }
  return 0;
}

}  // namespace

void android_main(android_app *app) {
  AppState state;
  app->userData = &state;
  app->onAppCmd = HandleCommand;
  app->onInputEvent = HandleInput;
  state.app = app;

  state.memory = rc_memory_create();
  if (state.memory == nullptr) {
    LogInfo("failed to allocate guest memory");
    return;
  }
  memset(&state.cpu, 0, sizeof(state.cpu));
  rc_memory_attach(&state.cpu, state.memory);

  HleConfig config;
  memset(&config, 0, sizeof(config));
  config.enable_audio = 0;
  config.enable_movies = 0;
  config.enable_memory_card = 0;
  config.log_mmio = 0;
  state.hle = hle_create(&state.cpu, &config);
  hle_attach_memory(state.hle, state.memory);

  LogInfoFormat("generated functions linked: %d",
                static_cast<int>(rc_generated_image.function_count));
  if (rc_generated_image.function_count != 0) {
    if (rc_generated_load_image(state.memory) != 0) {
      LogInfo("failed to load generated image segments");
    } else {
      LogInfo("generated image segments loaded");
    }
  }
  LogInfo("stage-1 shell ready; game execution starts at stage 2");

  while (true) {
    int timeout = (state.window_ready && !state.paused) ? 0 : -1;
    int events = 0;
    android_poll_source *source = nullptr;
    while (ALooper_pollOnce(timeout, nullptr, &events,
                            reinterpret_cast<void **>(&source)) >= 0) {
      if (source != nullptr)
        source->process(app, source);
      if (app->destroyRequested != 0) {
        hle_destroy(state.hle);
        rc_memory_destroy(state.memory);
        return;
      }
      timeout = 0;
    }

    if (state.window_ready && !state.paused) {
      RenderClearFrame(&state);
      usleep(16000);
    }
  }
}