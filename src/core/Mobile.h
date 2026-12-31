#pragma once
namespace ac {
void PrepareMobile();
// How many rows the picture has on a phone: the screen itself enlarges it, which
// costs nothing. 0 for all of its own. Before opening the window.
void ScreenRows(int rows);
// Pictures per second that suit a screen: each one, or one of every two when it
// is a fast one. A limit that does not divide the screen makes it stutter.
int SteadyRate();
}
