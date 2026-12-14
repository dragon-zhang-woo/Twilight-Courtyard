#pragma once
#include <string>
#include <vector>

namespace Screenshot {
std::vector<unsigned char> readFramebufferRgb(int w, int h);
bool saveRgbPng(const std::string& path, int w, int h, const std::vector<unsigned char>& rgbBottomUp);
bool saveFramebufferPng(const std::string& path, int w, int h);
std::vector<unsigned char> composeQuad2x2(int w, int h,
                                          const std::vector<unsigned char>& tl,
                                          const std::vector<unsigned char>& tr,
                                          const std::vector<unsigned char>& bl,
                                          const std::vector<unsigned char>& br);
std::vector<unsigned char> composeSplitLR(int w, int h,
                                          const std::vector<unsigned char>& left,
                                          const std::vector<unsigned char>& right);
bool saveFramebufferBmp(const std::string& path, int w, int h);
}
