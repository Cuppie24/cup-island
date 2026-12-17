#pragma once

#include "platform/win.h"

namespace cup::platform {

// Pass nullptr at shutdown. The callback runs on the UI thread.
void watchSnapBar(HWND render, int build, void (*tint)(bool));

} // namespace cup::platform
