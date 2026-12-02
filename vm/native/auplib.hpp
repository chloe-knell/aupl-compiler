#pragma once

// Umbrella header for every native class exposed to AUPL.
//
// This is the single list of native headers: it is used by the class
// registrator (vm/class_registrator.cpp) and included by C++ code generated
// from AUPL programs. When adding a native class, include its header here and
// register it in vm::register_classes.

// lang-integrated
#include "object.hpp"
#include "string.hpp"
#include "shared.hpp"
#include "list.hpp"

#ifndef MINIMAL_VM
// utils
#include "console.hpp"
#include "math.hpp"
#include "time.hpp"
#include "input.hpp"

// trivials
#include "vec2.hpp"
#include "vec2i.hpp"
#include "color.hpp"

// objects
#include "file.hpp"
#include "window.hpp"
#include "viewport.hpp"
#include "scene.hpp"
#include "renderer.hpp"

// ref-counted
#include "ref_counted.hpp"
#include "resource.hpp"
#include "image.hpp"
#include "texture.hpp"
#include "image_texture.hpp"

// nodes
#include "node.hpp"
#include "canvas_item.hpp"
#include "color_rect.hpp"
#include "curve_2d.hpp"
#include "sprite_2d.hpp"
#endif
