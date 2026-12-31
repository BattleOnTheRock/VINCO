    {  // what the mods want of the menu
        const lh::Host::Wishes wish = g_lua.takeWishes();
        const auto show = [] {
            if (!g_open) notify("A Lua mod opened its page - press F4");
            selectMenuPage(LUA_P);
        };
        if (wish.rebuild) {
            rebuildLuaModsPage();
            rebuildLuaPage();
        }
        tellLuaSwitches();
        if (wish.openMod >= 0 && static_cast<size_t>(wish.openMod) < g_lua.mods().size()) {
            g_luaMod = static_cast<size_t>(wish.openMod), g_luaPage = static_cast<size_t>(std::max(wish.openPage, 0));
            rebuildLuaPage();
            show();
        }
        if (wish.back && g_book.way.size() > 1 && g_book.way.back() == LUA_P) g_book.way.pop_back();
        vhphone::Writing words;  // asked from an app of the phone: written there, the menu stays shut
        words.title = vhphoneui::g_phone.page().title, words.text = vhui::stripLab(wish.askTitle), words.typed = wish.askStart, words.bytes = kMaxTypedName;
        while (words.typed.size() > kMaxTypedName) popUtf8(words.typed);
        words.then = [](bool kept, const std::string& typed) { if (kept && !cleanTypedName(typed).empty()) g_lua.answer(cleanTypedName(typed)); else g_lua.cancelAsk(); };
        if (wish.ask && !vhphoneui::g_phone.write(std::move(words))) {
            if (g_textEditPage == LUA_P) g_textEditPage = -1, rebuildLuaPage();  // without the row of the question before
            else if (g_textEditPage >= 0) g_textEdit = false, g_textEditCancel = true, tickTextEdit();  // a name in another page: left as with Esc
            luaQuestionRow(wish.askTitle);
            show();
            startTextEdit(LUA_P, vhui::stripLab(wish.askTitle), [](std::string typed) { g_lua.answer(typed), rebuildLuaPage(); }, [] { g_lua.cancelAsk(), rebuildLuaPage(); });
            std::string start = wish.askStart;
            while (start.size() > kMaxTypedName) popUtf8(start);
            std::lock_guard<std::mutex> lock(g_textEditLock);
            g_textEditBuf = std::move(start);
        }
    }
