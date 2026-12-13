#pragma once
class U8g2Canvas;

namespace wifiui {
void begin(U8g2Canvas &canvas);
bool active();
void open();
void close();
void tick(bool visible);
void draw();
void tap(int x, int y);
void step(int direction);
}
