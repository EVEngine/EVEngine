
#include "mouse/sdl/Cursor.h"
#include "common/Exception.h"

#if defined(EVE_MOUSE_IMAGE_CURSOR)
#include <SDL2/SDL_surface.h>
#include <limits>
#include <memory>
#include "image/ImageData.h"
#endif

namespace eve::mouse::sdl {

#if defined(EVE_MOUSE_IMAGE_CURSOR)
Cursor::Cursor(image::ImageData* image, int hotx, int hoty) : cursor(nullptr), is_custom(true) {
    if (!image || image->getFormat() != "RGBA8" || !image->getData())
        throw Exception("Cannot create custom cursor: expected RGBA8 image pixels");
    const int     width     = image->getWidth();
    const int     height    = image->getHeight();
    constexpr int rgbaBytes = 4;
    if (width <= 0 || height <= 0 || width > (std::numeric_limits<int>::max)() / rgbaBytes || hotx < 0 ||
        hotx >= width || hoty < 0 || hoty >= height)
        throw Exception("Cannot create custom cursor: invalid dimensions or hotspot");

    const std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> surface(
        SDL_CreateRGBSurfaceWithFormatFrom(image->getData(), width, height, 32, width * rgbaBytes,
                                           SDL_PIXELFORMAT_RGBA32),
        SDL_FreeSurface);
    if (!surface) throw Exception("Cannot create custom cursor surface: %s", SDL_GetError());
    cursor = SDL_CreateColorCursor(surface.get(), hotx, hoty);
    if (!cursor) throw Exception("Cannot create custom cursor: %s", SDL_GetError());
}
#else
Cursor::Cursor(image::ImageData *, int, int) : cursor(nullptr), is_custom(true) {
    throw Exception("Cannot create custom cursor: the image module is unavailable");
}
#endif

Cursor::Cursor(std::string cursortype)
	: cursor(nullptr)
	, is_custom(false)
	, systemType(cursortype)
{
	if (auto i = systemCursorEntries.find(cursortype); i != systemCursorEntries.end())
		cursor = SDL_CreateSystemCursor(i->second);
	else
		throw Exception("Cannot create system cursor: invalid type.");

	if (!cursor)
		throw Exception("Cannot create system cursor: %s", SDL_GetError());
}

Cursor::~Cursor()
{
	if (cursor)
		SDL_FreeCursor(cursor);
}

void *Cursor::getHandle() const
{
	return cursor;
}

std::map<std::string, SDL_SystemCursor> Cursor::systemCursorEntries =
{
	{"ARROW", SDL_SYSTEM_CURSOR_ARROW},
	{"IBEAM", SDL_SYSTEM_CURSOR_IBEAM},
	{"WAIT", SDL_SYSTEM_CURSOR_WAIT},
	{"CROSSHAIR", SDL_SYSTEM_CURSOR_CROSSHAIR},
	{"WAITARROW", SDL_SYSTEM_CURSOR_WAITARROW},
	{"SIZENWSE", SDL_SYSTEM_CURSOR_SIZENWSE},
	{"SIZENESW", SDL_SYSTEM_CURSOR_SIZENESW},
	{"SIZEWE", SDL_SYSTEM_CURSOR_SIZEWE},
	{"SIZENS", SDL_SYSTEM_CURSOR_SIZENS},
	{"SIZEALL", SDL_SYSTEM_CURSOR_SIZEALL},
	{"NO", SDL_SYSTEM_CURSOR_NO},
	{"HAND", SDL_SYSTEM_CURSOR_HAND},
};

}  // namespace eve::mouse::sdl
