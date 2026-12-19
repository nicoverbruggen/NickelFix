#pragma once

namespace nfx6 {
// Width of the centered text stroke in output pixels, for positions 0 to 8.
constexpr double strokeWidth(int position) { return position * 0.125; }
}
