// The few functions of raylib that the rules of the game call. The server has no
// window and does not link raylib, which would need a screen; only its header is used.
#include "raylib.h"
#if !defined(_WIN32) && !defined(__ANDROID__)
#include "net/Http.h"
// Only the PC of a friend needs the public mailbox; the server never asks anything of it.
int ac::net::HttpRequest(const std::string&, const std::string*, int, const std::function<bool(const char*, size_t)>&) { return 0; }
#endif
#include <algorithm>
#include <cmath>
extern "C" {
bool CheckCollisionRecs(Rectangle a, Rectangle b) { return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height && a.y + a.height > b.y; }
bool CheckCollisionCircles(Vector2 a, float ra, Vector2 b, float rb) { const float x = b.x - a.x, y = b.y - a.y, r = ra + rb; return x * x + y * y <= r * r; }
bool CheckCollisionCircleRec(Vector2 c, float radius, Rectangle r) {
    const float x = c.x - std::clamp(c.x, r.x, r.x + r.width), y = c.y - std::clamp(c.y, r.y, r.y + r.height);
    return x * x + y * y <= radius * radius;
}
// Map.cpp also paints the small maps of the menu, which never happens here.
void DrawRectangle(int, int, int, int, Color) {}
void DrawRectangleRounded(Rectangle, float, int, Color) {}
void DrawRectangleRoundedLines(Rectangle, float, int, Color) {}
}
