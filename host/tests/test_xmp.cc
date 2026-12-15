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

// Unit tests of the reading of the rating and colour label of an .xmp sidecar.
#include "../src/xmp.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <unistd.h>

using namespace mart;

static int failures = 0;
#define CHECK(c)                                                               \
    do {                                                                       \
        if (!(c)) {                                                            \
            ++failures;                                                        \
            std::cerr << __FILE__ << ":" << __LINE__                           \
                      << ": CHECK failed: " #c "\n";                           \
        }                                                                      \
    } while (0)

int main()
{
    auto m = xmp::parse(
        "<x:xmpmeta><rdf:RDF><rdf:Description xmp:Rating=\"4\" "
        "xmp:Label=\"Green\"/></rdf:RDF></x:xmpmeta>");
    CHECK(m.found && m.rating == 4 && m.label == 3);

    m = xmp::parse("<rdf:Description xmlns:xmp='x' xmp:Rating='2'>\n"
                   "<xmp:Label>Purple</xmp:Label></rdf:Description>");
    CHECK(m.rating == 2 && m.label == 5);

    m = xmp::parse("<xmp:Rating>5</xmp:Rating><xmp:Label>Red</xmp:Label>");
    CHECK(m.rating == 5 && m.label == 1);

    m = xmp::parse("<d xmp:Rating=\"-1\" xmp:Label=\"Chartreuse\"/>");
    CHECK(m.found && m.rating == 0 && m.label == 0);  // rejected, unknown

    m = xmp::parse("<d xmp:Rating=\"9\"/>");
    CHECK(m.rating == 0);
    m = xmp::parse("<d xmp:RatingPercent=\"75\" dc:xmp:Rating=\"3\"/>");
    CHECK(m.rating == 0);  // other names
    m = xmp::parse("");
    CHECK(m.found && m.rating == 0 && m.label == 0);

    // the sidecar files
    char dir[] = "/tmp/xmptestXXXXXX";
    CHECK(mkdtemp(dir));
    const std::string d = dir, img = d + "/a.arw";
    CHECK(xmp::sidecarPath(img).empty());
    CHECK(!xmp::read(img).found);
    std::ofstream(img + ".xmp") << "<d xmp:Rating=\"1\"/>";
    CHECK(xmp::sidecarPath(img) == img + ".xmp");
    CHECK(xmp::read(img).rating == 1);
    std::ofstream(d + "/a.xmp") << "<d xmp:Rating=\"3\"/>";
    CHECK(xmp::sidecarPath(img) == d + "/a.xmp");  // a.xmp first
    CHECK(xmp::read(img).rating == 3);
    std::remove((img + ".xmp").c_str());
    std::remove((d + "/a.xmp").c_str());
    rmdir(dir);

    if (failures) return 1;
    std::cout << "test_xmp: ok\n";
    return 0;
}
