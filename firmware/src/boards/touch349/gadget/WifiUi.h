#pragma once
class U8g2Canvas;

namespace wifiui {
void begin(U8g2Canvas &canvas);
bool active();
bool typing();
void open();
void editName(const char *name);
void close();
void tick(bool visible);
void draw();
void drawTitleKeys(const char *title, int layer, const char *const *actions);
void tap(int x, int y);
void step(int direction);
}
