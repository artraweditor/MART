/* -*- C++ -*-
 *
 *  This file is part of MART.
 *
 *  Copyright 2026 Alberto Griggio <alberto.griggio@gmail.com>
 *
 *  MART is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  MART is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with MART.  If not, see <http://www.gnu.org/licenses/>.
 */

// The rating and colour label of an image in an .xmp sidecar (what other
// editors and ART's own metadata sync write).
#pragma once
#include <string>

namespace mart {
namespace xmp {

struct Marks {
    bool found = false;  // there is a sidecar that could be read
    int rating = 0;      // 0..5 (0: none, and also a rejected image)
    int label = 0;       // 0: none, 1..5: red, yellow, green, blue, purple
};

// the sidecar of an image: `photo.xmp` or `photo.arw.xmp` (whichever exists,
// the first one in that order), or "" if there is none
std::string sidecarPath(const std::string &image);

// the marks in the text of a sidecar: `xmp:Rating` and `xmp:Label`, as
// attributes or elements
Marks parse(const std::string &text);

// parse(the sidecar of `image`); found is false if there is none
Marks read(const std::string &image);

}  // namespace xmp
}  // namespace mart
