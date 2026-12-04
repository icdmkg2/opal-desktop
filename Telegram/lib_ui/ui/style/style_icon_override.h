// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

namespace style {

// Lets the app swap icon artwork at runtime (icon packs). The callback
// gets the embedded icon bytes and returns SVG data to draw instead, or
// an empty array to keep the original. It may be called from any thread.
using IconMaskOverride = QByteArray(*)(const uchar *data, int size);

void SetIconMaskOverride(IconMaskOverride callback);

// Drops every cached icon so the override is asked again.
void RefreshIconMasks();

} // namespace style
