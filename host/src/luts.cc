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

#include "luts.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace mart {

namespace {

// what ART's Film Simulation reads: CTL scripts, CLF, Hald CLUT images and OCIO
// descriptions
const char *const EXTENSIONS[] = {"ctl",  "clf", "clfz", "png", "tif",
                                  "tiff", "jpg", "jpeg", "json"};

std::string lower(std::string s)
{
    for (auto &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// the known extension of a file name (lower case, without the dot), "" if it
// has none
std::string extensionOf(const std::string &name)
{
    auto dot = name.rfind('.');
    if (dot == std::string::npos || dot + 1 >= name.size()) return "";
    std::string e = lower(name.substr(dot + 1));
    for (auto x : EXTENSIONS)
        if (e == x) return e;
    return "";
}

void scan(const std::string &dir, const std::string &rel, int depth,
          std::vector<std::string> &out)
{
    DIR *d = opendir((rel.empty() ? dir : dir + "/" + rel).c_str());
    if (!d) return;
    while (dirent *e = readdir(d)) {
        std::string n = e->d_name;
        if (n.empty() || n[0] == '.') continue;
        std::string r = rel.empty() ? n : rel + "/" + n;
        struct stat st;
        if (stat((dir + "/" + r).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 3) scan(dir, r, depth + 1, out);
        } else if (S_ISREG(st.st_mode) && !extensionOf(n).empty()) {
            out.push_back(r);
        }
    }
    closedir(d);
}

// ART's English text of a key (`<data>/languages/default`, lines "KEY;text"),
// "" if it has none
std::string translation(const std::string &dataDir, const std::string &key)
{
    if (dataDir.empty() || key.empty()) return "";
    std::ifstream f(dataDir + "/languages/default");
    std::string line;
    while (std::getline(f, line)) {
        while (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() > key.size() && line[key.size()] == ';' &&
            line.compare(0, key.size(), key) == 0)
            return line.substr(key.size() + 1);
    }
    return "";
}

// the label of a CTL script (`// @ART-label: "Name"`), read as ART does: a
// JSON string, where "$KEY" or "$KEY;Name" is a translatable one (ART's English
// text of KEY, else Name). "" if it has none
std::string ctlLabel(const std::string &path, const std::string &dataDir)
{
    static const std::string tag = "@ART-label:";
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        size_t s = line.find_first_not_of(" \t");
        if (s == std::string::npos || line.compare(s, 2, "//") != 0) continue;
        s = line.find_first_not_of(" \t", s + 2);
        if (s == std::string::npos || line.compare(s, tag.size(), tag) != 0)
            continue;
        std::istringstream in(line.substr(s + tag.size()));
        nlohmann::json j;
        try {
            in >> j;
        } catch (const nlohmann::json::exception &) {
            continue;
        }
        if (!j.is_string()) continue;
        std::string name = j.get<std::string>();
        if (!name.empty() && name[0] == '$') {
            const auto semi = name.find(';');
            const std::string text = translation(
                dataDir, name.substr(1, semi == std::string::npos
                                            ? std::string::npos
                                            : semi - 1));
            name = !text.empty()              ? text
                   : semi == std::string::npos ? ""
                                               : name.substr(semi + 1);
        }
        if (!name.empty()) return name;
    }
    return "";
}

// the entries of the files of `dir`, ordered by the name that is shown
std::vector<nlohmann::json> entries(const std::string &dir,
                                    const std::string &idPrefix,
                                    const std::string &source,
                                    const std::string &dataDir)
{
    std::vector<std::string> files;
    scan(dir, "", 0, files);
    std::vector<nlohmann::json> r;
    for (auto &f : files) {
        const std::string file = f.substr(f.rfind('/') + 1);  // npos + 1 == 0
        const bool ctl = extensionOf(file) == "ctl";
        std::string label = ctl ? ctlLabel(dir + "/" + f, dataDir) : "";
        if (label.empty()) label = file.substr(0, file.rfind('.'));
        r.push_back({{"id", idPrefix + f},
                     {"name", f},
                     {"label", label},
                     // a script that others include, not one to choose
                     {"hidden", ctl && file[0] == '_'},
                     {"source", source},
                     {"path", dir + "/" + f}});
    }
    // ignoring case: "sigmoid" comes before "Teal"
    std::sort(r.begin(), r.end(),
              [](const nlohmann::json &a, const nlohmann::json &b) {
                  const std::string x = a["label"], y = b["label"];
                  if (lower(x) != lower(y)) return lower(x) < lower(y);
                  return a["name"].get<std::string>() <
                         b["name"].get<std::string>();
              });
    return r;
}

bool safeRelative(const std::string &rel)
{
    if (rel.empty() || rel[0] == '/') return false;
    size_t i = 0;
    while (i <= rel.size()) {
        size_t j = rel.find('/', i);
        if (j == std::string::npos) j = rel.size();
        std::string part = rel.substr(i, j - i);
        if (part.empty() || part == "." || part == "..") return false;
        i = j + 1;
    }
    return true;
}

// a file name: no path, no control characters, nothing hidden
std::string safeFileName(const std::string &name)
{
    std::string n;
    for (char c : name)
        n += (c == '/' || c == '\\' || static_cast<unsigned char>(c) < 32) ? '_'
                                                                           : c;
    n = n.substr(0, 100);
    while (!n.empty() && (n[0] == '.' || n[0] == ' ')) n.erase(0, 1);
    return n;
}

void makeDirs(const std::string &dir)
{
    for (size_t i = 1; i <= dir.size(); ++i)
        if (i == dir.size() || dir[i] == '/')
            mkdir(dir.substr(0, i).c_str(), 0755);
}

// the characters that GLib leaves as they are in the path of a URI, like ART's
// Glib::filename_to_uri
std::string encode(const std::string &s)
{
    static const char *const hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) ||
            std::string("-._~!$&'()*+,;=:@/").find(static_cast<char>(c)) !=
                std::string::npos)
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string decode(const std::string &s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() &&
            std::isxdigit(static_cast<unsigned char>(s[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            out +=
                static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

}  // namespace

Luts::Luts(std::string dir, std::string dataDir) :
    dir_(std::move(dir)), dataDir_(std::move(dataDir))
{
    while (dataDir_.size() > 1 && dataDir_.back() == '/') dataDir_.pop_back();
}

nlohmann::json Luts::list()
{
    nlohmann::json r = nlohmann::json::array();
    const auto add = [&](const std::string &dir, const std::string &prefix,
                         const std::string &source) {
        for (auto &e : entries(dir, prefix, source, dataDir_)) {
            e["uri"] = toUri(e["path"].get<std::string>());
            r.push_back(std::move(e));
        }
    };
    add(dir_, "d0:", "mine");
    // the LUTs that come with the app, in the `luts` folder of the data folder
    // of the engine (`file://S/luts/...`), where ART's Film Simulation looks
    // for its own: they can be used, not changed
    if (!dataDir_.empty()) add(dataDir_ + "/luts", "s0:", "bundled");
    return r;
}

nlohmann::json Luts::import(const std::string &fileName,
                            const std::string &bytes)
{
    if (bytes.empty() || bytes.size() > MAX_IMPORT)
        throw std::invalid_argument("a LUT file is 1 byte to 64 MiB");
    // the name may hold a subfolder ("ctlscripts/x.ctl"): each part is made safe
    std::string n;
    {
        size_t i = 0;
        while (i <= fileName.size()) {
            size_t j = fileName.find('/', i);
            if (j == std::string::npos) j = fileName.size();
            std::string part = fileName.substr(i, j - i);
            i = j + 1;
            if (part.empty()) continue;
            if (part == "." || part == "..") continue;  // never leaves the folder
            part = safeFileName(part);
            if (part.empty())
                throw std::invalid_argument("bad folder or file name");
            n += (n.empty() ? "" : "/") + part;
        }
    }
    if (n.empty() || !safeRelative(n) || extensionOf(n).empty())
        throw std::invalid_argument(
            "not a LUT: expected a .ctl, .clf, .png, .tif, .jpg or .json file");
    const auto lastSlash = n.rfind('/');
    makeDirs(lastSlash == std::string::npos ? dir_
                                            : dir_ + "/" + n.substr(0, lastSlash));
    struct stat st;
    if (stat(dir_.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
        throw std::invalid_argument("cannot make the folder for LUTs");
    const std::string path = dir_ + "/" + n;
    if (stat(path.c_str(), &st) == 0)
        throw ProfileExists("a LUT named \"" + n + "\" already exists");
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    f.close();
    if (!f) {
        std::remove(path.c_str());
        throw std::runtime_error("cannot store the LUT");
    }
    return {{"id", "d0:" + n}, {"name", n}, {"source", "mine"}};
}

nlohmann::json Luts::rename(const std::string &id, const std::string &newName)
{
    if (id.compare(0, 3, "s0:") == 0 && !path(id).empty())
        throw std::invalid_argument("a LUT that comes with MART cannot be renamed");
    const std::string from = path(id);
    if (from.empty()) throw std::out_of_range("no such LUT");
    const std::string oldRel = id.substr(3);
    const std::string ext =
        oldRel.substr(oldRel.rfind('.'));  // with the dot: the format stays
    std::string stem = safeFileName(newName);
    if (lower(stem).size() >= ext.size() &&
        lower(stem).compare(lower(stem).size() - ext.size(), ext.size(),
                            lower(ext)) == 0)
        stem.resize(stem.size() - ext.size());
    stem = safeFileName(stem);
    if (stem.empty()) throw std::invalid_argument("give the LUT a name");
    const auto slash = oldRel.rfind('/');
    const std::string newRel =
        (slash == std::string::npos ? "" : oldRel.substr(0, slash + 1)) + stem +
        ext;
    const std::string to = dir_ + "/" + newRel;
    struct stat st;
    if (newRel != oldRel && lower(newRel) != lower(oldRel) &&
        stat(to.c_str(), &st) == 0)
        throw ProfileExists("a LUT named \"" + stem + ext +
                            "\" already exists");
    if (std::rename(from.c_str(), to.c_str()) != 0)
        throw std::runtime_error("cannot rename the LUT");
    return {{"id", "d0:" + newRel}, {"name", newRel}, {"source", "mine"}};
}

void Luts::remove(const std::string &id)
{
    if (id.compare(0, 3, "s0:") == 0 && !path(id).empty())
        throw std::invalid_argument("a LUT that comes with MART cannot be deleted");
    const std::string file = path(id);
    if (file.empty()) throw std::out_of_range("no such LUT");
    if (unlink(file.c_str()) != 0)
        throw std::runtime_error("cannot delete the LUT");
}

std::string Luts::path(const std::string &id) const
{
    const bool bundled = id.compare(0, 3, "s0:") == 0;
    if (id.compare(0, 3, "d0:") != 0 && !(bundled && !dataDir_.empty()))
        return "";
    const std::string rel = id.substr(3);
    if (!safeRelative(rel) || extensionOf(rel).empty()) return "";
    std::string p = (bundled ? dataDir_ + "/luts" : dir_) + "/" + rel;
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) ? p : "";
}

std::string Luts::toUri(const std::string &path) const
{
    // ART's own files (the bundled luts/sigmoid.ctl) are in its data folder: S
    if (!dataDir_.empty() && path.compare(0, dataDir_.size() + 1, dataDir_ + "/") == 0) {
        const std::string rel = path.substr(dataDir_.size() + 1);
        return safeRelative(rel) ? "file://S/" + encode(rel) : "";
    }
    const std::string prefix = dir_ + "/";
    if (dir_.empty() || path.compare(0, prefix.size(), prefix) != 0) return "";
    const std::string rel = path.substr(prefix.size());
    if (!safeRelative(rel)) return "";
    // ART's U is its user folder, where its CTL scripts are in `ctlscripts`;
    // R is relative to the folder of LUTs of its preferences
    return (rel.compare(0, 11, "ctlscripts/") == 0 ? "file://U/" : "file://R/") +
           encode(rel);
}

std::string Luts::portable(const std::string &v) const
{
    // only what says where the file is on this machine: a URI that is relative
    // already is left as it is (R is not the same folder as U for ART)
    const bool absolute = !v.empty() && (v[0] == '/' ||
                                         v.compare(0, 8, "file:///") == 0 ||
                                         v.compare(0, 16, "file://localhost") == 0 ||
                                         v.compare(0, 9, "file://H/") == 0);
    if (!absolute) return v;
    const std::string uri = toUri(fromUri(v));
    return uri.empty() ? v : uri;
}

std::string Luts::portableInProfile(const std::string &text) const
{
    static const std::string key = "ClutFilename=", group = "Film Simulation]";
    std::string out;
    bool film = false;
    size_t i = 0;
    while (i < text.size()) {
        const size_t j = text.find('\n', i);
        const size_t end = j == std::string::npos ? text.size() : j + 1;
        std::string line = text.substr(i, end - i);
        std::string bare = line;
        while (!bare.empty() && (bare.back() == '\n' || bare.back() == '\r'))
            bare.pop_back();
        // "[Film Simulation]", or "[Snapshot_2 Film Simulation]"
        if (!bare.empty() && bare[0] == '[')
            film = bare == "[" + group ||
                   (bare.compare(0, 10, "[Snapshot_") == 0 &&
                    bare.size() > group.size() &&
                    bare.compare(bare.size() - group.size(), group.size(),
                                 group) == 0);
        if (film && bare.compare(0, key.size(), key) == 0)
            line = key + portable(bare.substr(key.size())) +
                   line.substr(bare.size());
        out += line;
        i = end;
    }
    return out;
}

std::string Luts::fromUri(const std::string &s,
                          const std::string &baseDir) const
{
    if (s.empty()) return "";
    if (s.compare(0, 7, "file://") != 0)
        return s[0] == '/' ? s : dir_ + "/" + s;
    const std::string rest = s.substr(7);
    const auto slash = rest.find('/');
    if (slash == std::string::npos) return "";
    const std::string host = rest.substr(0, slash),
                      path = decode(rest.substr(slash));
    if (host.empty() || host == "localhost") return path;
    // U: ART's user folder, which for MART is its folder of LUTs (so that
    // `file://U/ctlscripts/X.ctl` of a profile is `ctlscripts/X.ctl` here)
    // S: ART's data folder, MART's own bundled one (with luts/sigmoid.ctl)
    if (host == "S")
        return !dataDir_.empty() && safeRelative(path.substr(1))
                   ? dataDir_ + path
                   : "";
    // R: a relative name, which ART looks up in the folder of LUTs of its
    // preferences
    if (host == "R" || host == "U")
        return safeRelative(path.substr(1)) ? dir_ + path : "";
    if (host == "H") {
        const char *home = std::getenv("HOME");
        return home && safeRelative(path.substr(1)) ? std::string(home) + path
                                                    : "";
    }
    // B: relative to the folder of the profile file that has it (ART's basedir:
    // the folder of the image only for a sidecar)
    if (host == "B")
        return !baseDir.empty() && safeRelative(path.substr(1))
                   ? baseDir + path
                   : "";
    return "";
}

std::string Luts::resolveInProfile(const std::string &text,
                                   const std::string &baseDir) const
{
    std::string out;
    bool film = false;
    size_t i = 0;
    while (i < text.size()) {
        size_t j = text.find('\n', i);
        const size_t end = j == std::string::npos ? text.size() : j + 1;
        std::string line = text.substr(i, end - i);
        std::string bare = line;
        while (!bare.empty() && (bare.back() == '\n' || bare.back() == '\r'))
            bare.pop_back();
        if (!bare.empty() && bare[0] == '[')
            film = (bare == "[Film Simulation]");
        if (film && bare.compare(0, 13, "ClutFilename=") == 0) {
            const std::string v = bare.substr(13);
            // ART's R is relative to its own folder of LUTs: here it is MART's
            if (v.compare(0, 9, "file://R/") == 0 ||
                v.compare(0, 9, "file://U/") == 0 ||
                (!dataDir_.empty() && v.compare(0, 9, "file://S/") == 0) ||
                (!baseDir.empty() && v.compare(0, 9, "file://B/") == 0) ||
                (!v.empty() && v[0] != '/' &&
                 v.compare(0, 7, "file://") != 0)) {
                const std::string p = fromUri(v, baseDir);
                if (!p.empty()) {
                    const std::string eol =
                        line.substr(bare.size());  // the line ending, as it was
                    line = "ClutFilename=" + p + eol;
                }
            }
        }
        out += line;
        i = end;
    }
    return out;
}

}  // namespace mart
