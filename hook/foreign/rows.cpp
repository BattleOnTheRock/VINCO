// Pages and rows that plugins make with menuPageAdd and menuItemAdd: kept here, drawn by the menu (menu/foreign_page.inc), used by the player.
#include <algorithm>
#include <cstdio>
#include <deque>

#include "core.h"

namespace vinco::foreign {
namespace {
constexpr size_t kPages = 64, kRows = 200;  // of all plugins; of one page
struct Row { int kind, value, min, max, step, link; RowFn used; void* user; std::string label, options; };
struct Page { int id; Plugin* plugin; std::string title; std::vector<Row> rows; };
struct Used { int page, item, value; };
std::vector<Page> g_pages;
std::deque<Used> g_used;
int g_last = 0, g_open = 0;
std::atomic<uint32_t> g_version{1};

Page* pageOf(int id) {  // under the lock
    const auto at = std::find_if(g_pages.begin(), g_pages.end(), [&](const Page& p) { return p.id == id; });
    return at == g_pages.end() ? nullptr : &*at;
}
Page* pageOf(const Plugin& plugin, int id) {
    Page* const p = pageOf(id);
    return p && p->plugin == &plugin ? p : nullptr;
}
int fitting(const Row& r, int value) {
    switch (r.kind) {
    case VINCO_ROW_SWITCH: return value != 0;
    case VINCO_ROW_CHOICE: return std::clamp(value, 0, static_cast<int>(std::count(r.options.begin(), r.options.end(), '\n')));
    case VINCO_ROW_SLIDER: return std::clamp(value, r.min, r.max);
    default: return 0;
    }
}
std::string text(const char* t, size_t most) {
    std::string s = t ? t : "";
    if (s.size() > most) {
        s.resize(most);
        while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();
        if (!s.empty() && (s.back() & 0x80)) s.pop_back();  // the first byte of the letter that was cut
    }
    return s;
}
}  // namespace

int addPage(Plugin& plugin, const char* title) {
    if (!title || !*title || strlen(title) > 128) return 0;
    const Lock lock;
    if (g_pages.size() >= kPages) return 0;
    g_pages.push_back({++g_last, &plugin, title, {}});
    ++g_version;
    return g_last;
}
int addRow(Plugin& plugin, int page, const RowMade* r) {
    if (!r || r->size < sizeof *r || r->kind < VINCO_ROW_ACTION || r->kind > VINCO_ROW_INFO || !r->label || !*r->label) return -1;
    Row row{r->kind, 0, r->min, r->max, std::max(1, r->step), r->link, r->used, r->user, text(r->label, 255), text(r->options, 2047)};
    if (row.kind == VINCO_ROW_SLIDER && row.min > row.max) return -1;
    if (row.kind == VINCO_ROW_CHOICE && row.options.empty()) return -1;
    row.value = fitting(row, r->value);
    const Lock lock;
    Page* const p = pageOf(plugin, page);
    if (!p || p->rows.size() >= kRows || (row.kind == VINCO_ROW_LINK && !pageOf(plugin, row.link))) return -1;
    p->rows.push_back(std::move(row));
    ++g_version;
    return static_cast<int>(p->rows.size()) - 1;
}
bool setRow(Plugin& plugin, int page, int item, int value) {
    const Lock lock;
    Page* const p = pageOf(plugin, page);
    if (!p || item < 0 || item >= static_cast<int>(p->rows.size())) return false;
    Row& r = p->rows[static_cast<size_t>(item)];
    if (r.kind != VINCO_ROW_SWITCH && r.kind != VINCO_ROW_CHOICE && r.kind != VINCO_ROW_SLIDER) return false;
    if (const int now = fitting(r, value); now != r.value) r.value = now, ++g_version;
    return true;
}
bool openPage(Plugin& plugin, int page) {
    const Lock lock;
    if (!pageOf(plugin, page)) return false;
    g_open = page;
    return true;
}
uint32_t rowsVersion() { return g_version; }
void dropPages(Plugin& plugin) {
    const Lock lock;
    g_pages.erase(std::remove_if(g_pages.begin(), g_pages.end(), [&](const Page& p) { return p.plugin == &plugin; }), g_pages.end());
    if (!pageOf(g_open)) g_open = 0;
    ++g_version;
}

int rowsOf(const char* id, int from, VincoForeignRow* out, int most) {
    if (!id || !out || most < 1) return 0;
    const Lock lock;
    int at = 0, wrote = 0;
    const auto put = [&](const Page& p, int item, const Row* r) {
        if (at++ < from || wrote >= most) return;
        VincoForeignRow& o = out[wrote++];
        o = {};
        o.size = sizeof o, o.page = p.id, o.item = item;
        std::snprintf(o.label, sizeof o.label, "%s", r ? r->label.c_str() : p.title.c_str());
        if (!r) return;
        o.kind = r->kind, o.value = r->value, o.min = r->min, o.max = r->max, o.step = r->step, o.link = r->link;
        std::snprintf(o.options, sizeof o.options, "%s", r->options.c_str());
    };
    for (const Page& p : g_pages) {
        if (p.plugin->id != id || p.plugin->mute) continue;
        put(p, -1, nullptr);
        for (size_t i = 0; i < p.rows.size(); ++i) put(p, static_cast<int>(i), &p.rows[i]);
    }
    return wrote;
}
int useRow(int page, int item, int value) {
    const Lock lock;
    if (!pageOf(page) || g_used.size() >= 64) return 0;
    g_used.push_back({page, item, value});
    return 1;
}
int takeOpen() {
    const Lock lock;
    return std::exchange(g_open, 0);
}
void runUsedRows() {
    for (;;) {
        Used used{};
        Plugin* plugin = nullptr;
        RowFn fn = nullptr;
        void* user = nullptr;
        {
            const Lock lock;
            if (g_used.empty()) return;
            used = g_used.front();
            g_used.pop_front();
            Page* const p = pageOf(used.page);
            if (!p || p->plugin->mute || used.item < 0 || used.item >= static_cast<int>(p->rows.size())) continue;
            Row& r = p->rows[static_cast<size_t>(used.item)];
            used.value = r.value = fitting(r, used.value);
            ++g_version;
            if (r.kind == VINCO_ROW_INFO || r.kind == VINCO_ROW_LINK) continue;
            plugin = p->plugin, fn = r.used, user = r.user;
        }
        if (fn && !callPlugin(*plugin, "a row of its page", [&] { fn(used.page, used.item, used.value, user); })) {
            const Lock lock;  // a row that faults takes its page with it
            g_pages.erase(std::remove_if(g_pages.begin(), g_pages.end(), [&](const Page& p) { return p.id == used.page; }), g_pages.end());
            ++g_version;
        }
    }
}

}  // namespace vinco::foreign
