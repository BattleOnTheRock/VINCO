// What the preview programs (launch_preview, notes_preview, phone_preview) print: one JSON object a line for each thing that is drawn,
// in the order of drawing. tools/launch_preview.py makes the picture. The functions have the form a Canvas (menu/launch_ui.h) wants.
//   {"draw":"rect","x":0.1,"y":0.2,"w":0.3,"h":0.04,"rgba":4278190335}
//   {"draw":"shape","points":[[0.1,0.2],[0.3,0.2],[0.2,0.4]],"rgba":...}            a filled polygon
//   {"draw":"blend","points":[...],"rgba":...,"to":...,"x":0.1,"y":0.2,"x1":0.1,"y1":0.6}   a filled polygon, from one colour at x, y to the other at x1, y1
//   {"draw":"text","text":"Start","align":"centre","x":0.5,"y":0.4,"size":0.02,"rgba":...}
//   {"draw":"picture","x":0,"y":0,"w":1,"h":1}                                      the picture given to launch_preview.py
//   {"draw":"tile","page":"thumbs/vehicle_0.png","part":[2,2,240,135],"x":0.1,"y":0.2,"w":0.1,"h":0.1}   a part of a page of the libraries, in its pixels
// Places are parts of the screen's width (x, w) and height (y, h, size). A text begins at x (left), has its middle there (centre) or ends
// there (right); y is the top of its line. The colour is one number, red in its highest byte, then green, blue, and how solid it is.
// "standIn":true: only there so that the preview has something behind it, a street or a person; make_gallery.py leaves it out.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace preview {

inline std::FILE* g_file = nullptr;  // where the records go; null: to the standard output
inline bool g_standIn = false;
struct StandIn {  // everything drawn while it lives is one
    StandIn() { g_standIn = true; }
    ~StandIn() { g_standIn = false; }
    StandIn(const StandIn&) = delete;
    StandIn& operator=(const StandIn&) = delete;
};

// Six places behind the point: a five-hundredth of a pixel. The last bits of a float are left out, so that a rounding that changes with the
// compiler does not push an edge that lies between two pixels to the other one.
inline std::string number(float value) {
    char digits[64];
    std::snprintf(digits, sizeof digits, "%.6f", static_cast<double>(value));
    return digits;
}

class Record {
public:
    explicit Record(const char* draw) { quoted("draw", draw); }
    Record& quoted(const char* name, const char* utf8) {
        begin(name) += '"';
        for (const char* p = utf8; *p; ++p) {
            const auto byte = static_cast<unsigned char>(*p);
            if (byte < 0x20) {
                char escaped[8];
                std::snprintf(escaped, sizeof escaped, "\\u%04x", byte);
                line_ += escaped;
                continue;
            }
            if (byte == '"' || byte == '\\') line_ += '\\';
            line_ += *p;
        }
        line_ += '"';
        return *this;
    }
    Record& plain(const char* name, const std::string& json) { return begin(name) += json, *this; }
    Record& place(float x, float y) { return plain("x", number(x)).plain("y", number(y)); }
    Record& extent(float w, float h) { return plain("w", number(w)).plain("h", number(h)); }
    Record& colour(uint32_t rgba) { return plain("rgba", std::to_string(rgba)); }
    void print() {
        if (g_standIn) plain("standIn", "true");
        std::fprintf(g_file ? g_file : stdout, "%s}\n", line_.c_str());
    }

private:
    std::string& begin(const char* name) {
        line_ += line_.empty() ? '{' : ',';
        line_ += '"', line_ += name, line_ += "\":";
        return line_;
    }
    std::string line_;
};

inline void rect(float x, float y, float w, float h, uint32_t rgba) { Record("rect").place(x, y).extent(w, h).colour(rgba).print(); }

inline void shape(const float* xy, int corners, uint32_t rgba) {
    std::string points;
    for (int i = 0; i < corners; ++i) {
        points += i ? ",[" : "[";
        points += number(xy[2 * i]) + "," + number(xy[2 * i + 1]) + "]";
    }
    Record("shape").plain("points", "[" + points + "]").colour(rgba).print();
}

inline void blend(const float* xy, int corners, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    std::string points;
    for (int i = 0; i < corners; ++i) {
        points += i ? ",[" : "[";
        points += number(xy[2 * i]) + "," + number(xy[2 * i + 1]) + "]";
    }
    Record("blend").plain("points", "[" + points + "]").colour(from).plain("to", std::to_string(to)).place(x0, y0).plain("x1", number(x1)).plain("y1", number(y1)).print();
}

inline void text(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    const char* const where = align == 1 ? "centre" : align == 2 ? "right" : "left";
    Record("text").quoted("text", utf8).quoted("align", where).place(x, y).plain("size", number(size)).colour(rgba).print();
}

// There is one picture for all, so which one is wanted does not matter; the pages ask for it as solid as it is.
inline void picture(int, float x, float y, float w, float h, float) { Record("picture").place(x, y).extent(w, h).print(); }

inline void tile(const char* page, int left, int top, int wide, int tall, float x, float y, float w, float h) {
    Record("tile").quoted("page", page).plain("part", "[" + std::to_string(left) + "," + std::to_string(top) + "," + std::to_string(wide) + "," + std::to_string(tall) + "]").place(x, y).extent(w, h).print();
}

}  // namespace preview
