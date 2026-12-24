// A picture of a part of the screen, taken once from the frame that is about to be shown (the launcher's character cards).
#pragma once
#include <string>
namespace shot {
void Take(const std::string &bmpPath, float x0, float y0, float x1, float y1);   // 0..1 of the screen; asks for the next frame
bool Finish(int timeoutMs);   // waits for that frame and writes the file; false = no picture (nothing else changes)
}  // namespace shot
