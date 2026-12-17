#pragma once

#include "gfx/canvas.h"
#include "gfx/color.h"
#include "gfx/image.h"
#include "gfx/rect.h"

void mesh_draw_ambient(Canvas *canvas, const Image *cover, Rect area, Color fallback);
