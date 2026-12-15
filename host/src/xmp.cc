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

#include "xmp.h"
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace mart {
namespace xmp {

namespace {

bool exists(const std::string &p)
{
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// the value of `name` as an attribute (name="v") or an element
// (<name>v</name>), or false
bool find(const std::string &t, const std::string &name, std::string &out)
{
    for (size_t pos = 0; (pos = t.find(name, pos)) != std::string::npos;
         pos += name.size()) {
        // a whole name: not the tail of another (`dc:xmp:Rating`) or its head
        // (`xmp:RatingPercent`)
        if (pos > 0 && (isalnum((unsigned char)t[pos - 1]) || t[pos - 1] == ':'))
            continue;
        size_t e = pos + name.size();
        if (e >= t.size()) break;
        if (t[e] == '>') {  // element
            size_t end = t.find('<', e + 1);
            if (end == std::string::npos) return false;
            out = t.substr(e + 1, end - e - 1);
            return true;
        }
        size_t i = e;
        while (i < t.size() && isspace((unsigned char)t[i])) ++i;
        if (i < t.size() && t[i] == '=') {  // attribute
            ++i;
            while (i < t.size() && isspace((unsigned char)t[i])) ++i;
            if (i < t.size() && (t[i] == '"' || t[i] == '\'')) {
                size_t end = t.find(t[i], i + 1);
                if (end == std::string::npos) return false;
                out = t.substr(i + 1, end - i - 1);
                return true;
            }
        }
    }
    return false;
}

std::string trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

}  // namespace

std::string sidecarPath(const std::string &image)
{
    auto slash = image.rfind('/');
    auto dot = image.rfind('.');
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash) &&
        dot > 0) {
        std::string p = image.substr(0, dot) + ".xmp";
        if (exists(p)) return p;
    }
    std::string p = image + ".xmp";
    return exists(p) ? p : "";
}

Marks parse(const std::string &text)
{
    Marks m;
    m.found = true;
    std::string v;
    if (find(text, "xmp:Rating", v)) {
        char *end = nullptr;
        std::string s = trim(v);
        long n = std::strtol(s.c_str(), &end, 10);
        if (!s.empty() && end && *end == 0 && n >= 1 && n <= 5)
            m.rating = int(n);  // -1 (rejected) and 0 mean no stars
    }
    if (find(text, "xmp:Label", v)) {
        v = trim(v);
        static const char *const names[] = {"Red", "Yellow", "Green", "Blue",
                                            "Purple"};
        for (int i = 0; i < 5; ++i)
            if (v == names[i]) m.label = i + 1;
    }
    return m;
}

Marks read(const std::string &image)
{
    const std::string p = sidecarPath(image);
    if (p.empty()) return {};
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    std::ostringstream s;
    s << f.rdbuf();
    if (s.str().size() > (4u << 20)) return {};  // not a sidecar
    return parse(s.str());
}

}  // namespace xmp
}  // namespace mart
