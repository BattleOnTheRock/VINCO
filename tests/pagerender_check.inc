// What eyes would find on a rendered page, found without eyes (2026-12-22): every picture the page renderer writes is
// also measured with DirectWrite, the font the overlay uses. render.log then has one line per fault:
//   check: <picture>: WIDER     <text>  sticks <n> px out of its box      (its button, card or panel)
//   check: <picture>: OVERLAP   <text> | <text>                            (two texts share pixels)
//   check: <picture>: OUTSIDE   <text>                                     (it leaves the screen)
//   check: <picture>: INTERNAL  <text>                                     (a hash or a note of ours that no player needs)
//   check: <picture>: CUT       <text>                                     (shortened with ...; told, not counted)
// and at the end of a walk "check: <n> faults, <m> texts cut". tests/page_fit_test.py runs the pages in three languages with it.
// Texts that something opaque covers later (a dialog over the page) do not count.
namespace pagecheck {
struct Box { float x0, y0, x1, y1; };
int g_faults = 0, g_cuts = 0;
std::set<std::wstring> g_told;

Box extent(Painter& p, const Item& it) {  // pixels of 1920 x 1080
    const float px = std::max(6.f, it.h * 1080.f);
    float w = 0.f, line = px * 1.33f;
    IDWriteTextLayout* lay = nullptr;
    IDWriteTextFormat* fmt = p.format(px, 0, static_cast<int>(it.sx), static_cast<int>(it.sy));
    if (fmt && SUCCEEDED(p.dw->CreateTextLayout(it.str.c_str(), static_cast<UINT32>(it.str.size()), fmt, 4000.f, 400.f, &lay)) && lay) {
        DWRITE_TEXT_METRICS m{};
        if (SUCCEEDED(lay->GetMetrics(&m))) w = m.width, line = m.height;
        lay->Release();
    }
    const float x = it.x * 1920.f, y = it.y * 1080.f;
    const float x0 = it.align == 1 ? x - w / 2 : it.align == 2 ? x - w : x;
    // the ink of a line: from its capitals' top to its base line (accents and descenders may touch a neighbour)
    return {x0, y + line * 0.28f, x0 + w, y + line * 0.80f};
}

template <typename Say>
void look(Painter& p, const std::vector<Item>& frame, const Say& say) {
    struct Text { const Item* it; Box b; size_t at; };
    std::vector<Text> texts;
    const auto rectOf = [](const Item& r) { return Box{r.x * 1920.f, r.y * 1080.f, (r.x + r.w) * 1920.f, (r.y + r.h) * 1080.f}; };
    for (size_t i = 0; i < frame.size(); ++i) {
        const Item& it = frame[i];
        if (it.kind != TEXT_ || (it.rgba & 0xFF) < 0x30 || it.str.find_first_not_of(L" ") == std::wstring::npos) continue;
        const Box b = extent(p, it);
        const float mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2;
        bool covered = false;
        for (size_t k = i + 1; k < frame.size() && !covered; ++k) {
            const Item& r = frame[k];
            if ((r.kind != RECT_ && r.kind != SHAPE_) || (r.rgba & 0xFF) < 0xD0) continue;  // a round panel is one shape
            const Box q = rectOf(r);
            covered = mx > q.x0 && mx < q.x1 && my > q.y0 && my < q.y1;
        }
        if (!covered) texts.push_back({&it, b, i});
    }
    for (const Text& t : texts) {
        const std::wstring& s = t.it->str;
        for (const wchar_t* no : {L"Unresolved model", L"REPLACES TODAY", L"Replaces today"})
            if (s.find(no) != std::wstring::npos) say(L"INTERNAL", s, L"", true);
        if (s.size() > 1 && ((s.find(L"\u2026") == s.size() - 1 && s[s.size() - 2] != L' ') || (s.size() > 3 && s.compare(s.size() - 3, 3, L"...") == 0))) say(L"CUT", s, L"", false);
        if (t.b.x0 < -1.f || t.b.x1 > 1921.f || t.b.y1 > 1081.f) { say(L"OUTSIDE", s, L"", true); continue; }
        // the box: an opaque shape right under the whole text, or the smallest filled rectangle under the point the text hangs on that is as high as the text
        const float x = t.it->x * 1920.f, ax = t.it->align == 2 ? x - 2.f : t.it->align == 0 ? x + 2.f : x, my = (t.b.y0 + t.b.y1) / 2;
        Box box{};
        float best = 1e12f;
        bool ground = false;  // from the text down to the first opaque thing: what lies under that cannot be its box
        for (size_t k = t.at; k-- > 0 && !ground;) {
            const Item& r = frame[k];
            if (r.kind != RECT_ && r.kind != SHAPE_) continue;
            const Box q = rectOf(r);
            if (r.kind == SHAPE_) {  // the pill of a notice is one shape. Only when all of the text is on it: an arrow or a dot is nobody's box
                if ((r.rgba & 0xFF) >= 0xD0 && best > 1e11f && q.x0 <= t.b.x0 && q.x1 >= t.b.x1 && q.y0 <= t.b.y0 && q.y1 >= t.b.y1) best = 0.f, box = q, ground = true;
                continue;
            }
            if (ax < q.x0 || ax > q.x1 || my < q.y0 || my > q.y1 || q.y1 - q.y0 < (t.b.y1 - t.b.y0) * 0.9f || q.x1 - q.x0 < 10.f) continue;
            const float area = (q.x1 - q.x0) * (q.y1 - q.y0);
            if (area < best) best = area, box = q;
            ground = (r.rgba & 0xFF) >= 0xD0;
        }
        if (best < 1e12f) {
            const float out = std::max(box.x0 - t.b.x0, t.b.x1 - box.x1);
            if (out > 2.f) say(L"WIDER", s, L"  sticks " + std::to_wstring(static_cast<int>(out + 0.5f)) + L" px out of its box", true);
        }
    }
    for (size_t i = 0; i < texts.size(); ++i)
        for (size_t k = i + 1; k < texts.size(); ++k) {
            const Box &a = texts[i].b, &b = texts[k].b;
            const float w = std::min(a.x1, b.x1) - std::max(a.x0, b.x0), h = std::min(a.y1, b.y1) - std::max(a.y0, b.y0);
            if (w <= 2.f || h <= 1.5f) continue;
            if (texts[i].it->str == texts[k].it->str && h > (a.y1 - a.y0) * 0.6f && w > (a.x1 - a.x0) * 0.6f) continue;  // a shadow under the same text
            say(L"OVERLAP", texts[i].it->str, L" | " + texts[k].it->str, true);
        }
}

void run(Painter& p, const std::vector<Item>& frame, const std::wstring& picture) {
    look(p, frame, [&](const wchar_t* what, const std::wstring& text, const std::wstring& more, bool fault) {
        const std::wstring key = std::wstring(what) + text + more;
        ++(fault ? g_faults : g_cuts);
        if (!g_told.insert(key).second) return;  // the same on every page: told once
        const auto at = std::find_if(frame.begin(), frame.end(), [&](const Item& i) { return i.kind == TEXT_ && i.str == text; });
        logf("check: %s: %s\t%s%s  (at %.0f, %.0f)", narrow(picture).c_str(), narrow(what).c_str(), narrow(text).c_str(), narrow(more).c_str(),
             at == frame.end() ? 0.f : at->x * 1920.f, at == frame.end() ? 0.f : at->y * 1080.f);
    });
}
}  // namespace pagecheck
