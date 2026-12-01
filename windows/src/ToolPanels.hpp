// =============================================================================
//  ToolPanels.hpp — 「猫猫工作台」: a cat-attached productivity panel for KuroCat
//  (Windows native build only; included by main.cpp inside its anonymous namespace)
//
//  三块内容，挂在猫咪身边：
//    · 便利贴   多张彩色便签，内嵌原生 EDIT（支持中文输入法），自动保存
//    · 计划表   一周视图（周一到周日），每天各自留档；勾选后打勾划线
//    · 计时器   下班倒计时灯（含「已下班 / 加班」状态）+ 番茄钟 + 健康提醒
//
//  设计约定：所有尺寸都是 96-DPI 设计单位，绘制时统一乘 DPI 缩放 k；
//  面板是独立顶层窗口（不是猫窗口的子窗口），因为猫窗口是 WS_EX_NOACTIVATE +
//  逐帧 UpdateLayeredWindow 的透明覆盖层，子控件会把贴图打乱。
// =============================================================================
#pragma once

// 注意：这个文件是被 main.cpp 在匿名命名空间内部 #include 的，所以这里**不能**再
// include 标准库头（第一次被拉进匿名命名空间会把 std 塞进去，整个 TU 直接编译失败）。
// 依赖的 <string> <vector> <map> <algorithm> <cmath> <cstdarg> <cstdio> 由 main.cpp 统一引入。

// -----------------------------------------------------------------------------
// 小工具
// -----------------------------------------------------------------------------
template <typename T>
static T wbClamp(const T& v, const T& lo, const T& hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline std::wstring wbFmt(const wchar_t* fmt, ...) {
    wchar_t buf[512] = {};
    va_list ap;
    va_start(ap, fmt);
    vswprintf(buf, 512, fmt, ap);
    va_end(ap);
    return std::wstring(buf);
}


// 秒 -> "H:MM:SS"（>=1h）或 "MM:SS"
inline std::wstring wbFmtClock(double seconds) {
    long long s = (long long)std::llround(seconds);
    if (s < 0) s = 0;
    long long h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    if (h > 0) return wbFmt(L"%lld:%02lld:%02lld", h, m, sec);
    return wbFmt(L"%02lld:%02lld", m, sec);
}

inline std::wstring wbFmtHM(int minutes) {
    int m = ((minutes % 1440) + 1440) % 1440;
    return wbFmt(L"%02d:%02d", m / 60, m % 60);
}

inline std::wstring wbTodayString() {
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    return wbFmt(L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
}

inline std::wstring wbTodayLabel(bool en) {
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    static const wchar_t* zhWeek[] = { L"周日", L"周一", L"周二", L"周三", L"周四", L"周五", L"周六" };
    static const wchar_t* enWeek[] = { L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat" };
    int wd = st.wDayOfWeek % 7;
    if (en) return wbFmt(L"%04d-%02d-%02d · %ls", st.wYear, st.wMonth, st.wDay, enWeek[wd]);
    return wbFmt(L"%02d月%02d日 · %ls", st.wMonth, st.wDay, zhWeek[wd]);
}

// 当前本地时间距 0 点的秒数
inline double wbSecondsOfDay() {
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    return (double)st.wHour * 3600.0 + (double)st.wMinute * 60.0 + (double)st.wSecond
         + (double)st.wMilliseconds / 1000.0;
}

// -----------------------------------------------------------------------------
// 日期工具（计划表按天存，只处理 "YYYY-MM-DD" 这种日期字符串）
// -----------------------------------------------------------------------------
inline SYSTEMTIME wbDateToSys(const std::wstring& date) {
    SYSTEMTIME st = {};
    swscanf_s(date.c_str(), L"%hu-%hu-%hu", &st.wYear, &st.wMonth, &st.wDay);
    // swscanf 不会填 wDayOfWeek，过一遍 FILETIME 让它归一化（星期几、闰月等）
    FILETIME ft = {};
    SYSTEMTIME norm = {};
    if (SystemTimeToFileTime(&st, &ft) && FileTimeToSystemTime(&ft, &norm)) return norm;
    return st;
}

inline std::wstring wbSysToDate(const SYSTEMTIME& st) {
    return wbFmt(L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
}

inline std::wstring wbDateAddDays(const std::wstring& date, int days) {
    SYSTEMTIME st = wbDateToSys(date);
    if (st.wYear < 1970) return date;
    FILETIME ft = {};
    if (!SystemTimeToFileTime(&st, &ft)) return date;
    ULARGE_INTEGER u = {};
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (long long)days * 864000000000LL;
    ft.dwLowDateTime = u.LowPart;
    ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME out = {};
    if (!FileTimeToSystemTime(&ft, &out)) return date;
    return wbSysToDate(out);
}

// 0 = 周一 … 6 = 周日
inline int wbWeekdayIndex(const std::wstring& date) {
    SYSTEMTIME st = wbDateToSys(date);
    return ((int)st.wDayOfWeek + 6) % 7;
}

inline std::wstring wbWeekStartOf(const std::wstring& date) {
    return wbDateAddDays(date, -wbWeekdayIndex(date));
}

inline int wbDaysBetween(const std::wstring& from, const std::wstring& to) {
    SYSTEMTIME a = wbDateToSys(from), b = wbDateToSys(to);
    FILETIME fa = {}, fb = {};
    if (!SystemTimeToFileTime(&a, &fa) || !SystemTimeToFileTime(&b, &fb)) return 0;
    ULARGE_INTEGER ua = {}, ub = {};
    ua.LowPart = fa.dwLowDateTime; ua.HighPart = fa.dwHighDateTime;
    ub.LowPart = fb.dwLowDateTime; ub.HighPart = fb.dwHighDateTime;
    return (int)(((long long)ub.QuadPart - (long long)ua.QuadPart) / 864000000000LL);
}

inline std::wstring wbMonthDayText(const std::wstring& date, bool en) {
    SYSTEMTIME st = wbDateToSys(date);
    if (en) {
        static const wchar_t* mon[] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
                                        L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
        int m = wbClamp((int)st.wMonth, 1, 12) - 1;
        return wbFmt(L"%ls %d", mon[m], (int)st.wDay);
    }
    return wbFmt(L"%02d月%02d日", (int)st.wMonth, (int)st.wDay);
}

inline std::wstring wbWeekdayShort(const std::wstring& date, bool en) {
    static const wchar_t* zh[] = { L"一", L"二", L"三", L"四", L"五", L"六", L"日" };
    static const wchar_t* enw[] = { L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun" };
    int i = wbClamp(wbWeekdayIndex(date), 0, 6);
    return en ? std::wstring(enw[i]) : std::wstring(zh[i]);
}

// -----------------------------------------------------------------------------
// 数据模型（持久化到 %APPDATA%\KuroCat\workbench.json）
// -----------------------------------------------------------------------------
struct WbNote {
    std::wstring text;
    int color = 0; // 0..4
};

struct WbTask {
    std::wstring text;
    bool done = false;
};

struct WbSettings {
    int offworkMin = 18 * 60;   // 下班时间（当日分钟数）
    int workStartMin = 9 * 60;  // 上班时间，用于进度灯比例
    bool offworkOn = true;
    int pomoWork = 25;
    int pomoBreak = 5;
    int pomoLong = 15;
    int pomoEvery = 4;          // 每 N 个番茄长休息
    bool remindOn = true;
    int remindMin = 45;
    bool follow = true;         // true = 贴在猫咪身边，false = 自由悬浮
    int panelX = -99999;
    int panelY = -99999;
    int tab = 0;
};

struct WbData {
    std::vector<WbNote> notes;
    // 计划表按日期存：一周里每天的任务都各自保留，明天照样能看到今天写了什么。
    std::map<std::wstring, std::vector<WbTask>> plans; // "YYYY-MM-DD" -> tasks
    std::wstring planSelected; // 当前选中的日期（空 = 今天）
    std::wstring planToday;    // 上次落盘时的「今天」，跨天时用来把选中日跟进到新的一天
    WbSettings s;

    bool dirty = false;
    double dirtyAt = 0.0;
};

// 精确的 UTF-8 落盘：先写 .tmp 再原子替换，避免断电 / 崩溃留半个文件。
inline std::wstring wbDataDir() {
    return SkinLibrary::baseDir();
}

inline std::wstring wbDataPath() {
    return wbDataDir() + L"\\workbench.json";
}

inline void wbEnsureDataDir() {
    SHCreateDirectoryExW(nullptr, wbDataDir().c_str(), nullptr);
}

inline bool wbReadFileBytes(const std::wstring& path, std::string& out) {
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size = {};
    if (GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart < (16 << 20)) {
        out.resize((size_t)size.QuadPart);
        DWORD read = 0;
        if (!ReadFile(h, &out[0], (DWORD)out.size(), &read, nullptr) || read != out.size()) out.clear();
    }
    CloseHandle(h);
    return !out.empty();
}

inline bool wbWriteFileBytes(const std::wstring& path, const std::string& bytes) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(h, bytes.data(), (DWORD)bytes.size(), &written, nullptr) != FALSE
              && written == (DWORD)bytes.size();
    CloseHandle(h);
    if (!ok) { DeleteFileW(tmp.c_str()); return false; }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

inline std::wstring wbJsonEscape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        switch (c) {
            case L'"':  out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20) out += wbFmt(L"\\u%04x", (unsigned)c);
                else out += c;
        }
    }
    return out;
}

inline void wbSaveData(WbData& d) {
    wbEnsureDataDir();
    std::wstring j = L"{\n  \"version\": 2,\n";
    j += L"  \"notes\": [";
    for (size_t i = 0; i < d.notes.size(); ++i) {
        j += (i ? L",\n    " : L"\n    ");
        j += L"{ \"color\": " + std::to_wstring(d.notes[i].color) + L", \"text\": \"" + wbJsonEscape(d.notes[i].text) + L"\" }";
    }
    j += d.notes.empty() ? L"],\n" : L"\n  ],\n";

    j += L"  \"planToday\": \"" + wbJsonEscape(d.planToday) + L"\",\n";
    j += L"  \"planSelected\": \"" + wbJsonEscape(d.planSelected) + L"\",\n";
    {
        // 一周视图：按天存，保留最近 180 天，避免文件无限膨胀
        const std::wstring oldest = d.planToday.empty() ? std::wstring() : wbDateAddDays(d.planToday, -180);
        bool firstDay = true;
        std::wstring plansJson;
        for (const auto& kv : d.plans) {
            if (kv.first.size() != 10) continue;
            if (!oldest.empty() && kv.first < oldest) continue;
            plansJson += firstDay ? L"\n    " : L",\n    ";
            firstDay = false;
            plansJson += L"\"" + wbJsonEscape(kv.first) + L"\": [";
            for (size_t i = 0; i < kv.second.size(); ++i) {
                plansJson += (i ? L", " : L" ");
                plansJson += L"{ \"done\": " + std::wstring(kv.second[i].done ? L"true" : L"false")
                           + L", \"text\": \"" + wbJsonEscape(kv.second[i].text) + L"\" }";
            }
            plansJson += L" ]";
        }
        j += L"  \"plans\": {";
        j += firstDay ? L"},\n" : (plansJson + L"\n  },\n");
    }

    const WbSettings& s = d.s;
    j += L"  \"settings\": {\n";
    j += L"    \"offworkMin\": " + std::to_wstring(s.offworkMin) + L",\n";
    j += L"    \"workStartMin\": " + std::to_wstring(s.workStartMin) + L",\n";
    j += L"    \"offworkOn\": " + std::wstring(s.offworkOn ? L"true" : L"false") + L",\n";
    j += L"    \"pomoWork\": " + std::to_wstring(s.pomoWork) + L",\n";
    j += L"    \"pomoBreak\": " + std::to_wstring(s.pomoBreak) + L",\n";
    j += L"    \"pomoLong\": " + std::to_wstring(s.pomoLong) + L",\n";
    j += L"    \"pomoEvery\": " + std::to_wstring(s.pomoEvery) + L",\n";
    j += L"    \"remindOn\": " + std::wstring(s.remindOn ? L"true" : L"false") + L",\n";
    j += L"    \"remindMin\": " + std::to_wstring(s.remindMin) + L",\n";
    j += L"    \"follow\": " + std::wstring(s.follow ? L"true" : L"false") + L",\n";
    j += L"    \"panelX\": " + std::to_wstring(s.panelX) + L",\n";
    j += L"    \"panelY\": " + std::to_wstring(s.panelY) + L",\n";
    j += L"    \"tab\": " + std::to_wstring(s.tab) + L"\n";
    j += L"  }\n}\n";
    wbWriteFileBytes(wbDataPath(), wideToUtf8(j));
}

inline int wbInt(const skinjson::Value* v, int defVal) {
    if (!v) return defVal;
    if (v->type == skinjson::Value::JNumber) return (int)std::lround(v->n);
    return defVal;
}
inline bool wbBool(const skinjson::Value* v, bool defVal) {
    if (!v) return defVal;
    if (v->type == skinjson::Value::JBool) return v->b;
    if (v->type == skinjson::Value::JNumber) return v->n != 0;
    return defVal;
}
inline std::wstring wbStr(const skinjson::Value* v, const std::wstring& defVal = L"") {
    if (!v || v->type != skinjson::Value::JString) return defVal;
    return utf8ToWide(v->s);
}

inline void wbLoadData(WbData& d) {
    std::string bytes;
    if (!wbReadFileBytes(wbDataPath(), bytes)) return;
    skinjson::Value root;
    std::string err;
    skinjson::Parser parser(bytes);
    if (!parser.parseDocument(root, err) || root.type != skinjson::Value::JObject) return;

    d.notes.clear();
    d.plans.clear();
    if (const skinjson::Value* notes = root.get("notes")) {
        if (notes->type == skinjson::Value::JArray) {
            for (const skinjson::Value& n : notes->items) {
                if (n.type != skinjson::Value::JObject) continue;
                WbNote note;
                note.text = wbStr(n.get("text"));
                note.color = wbClamp(wbInt(n.get("color"), 0), 0, 4);
                d.notes.push_back(note);
            }
        }
    }
    if (const skinjson::Value* plans = root.get("plans")) {
        if (plans->type == skinjson::Value::JObject) {
            for (size_t i = 0; i < plans->keys.size() && i < plans->items.size(); ++i) {
                const std::wstring day = utf8ToWide(plans->keys[i]);
                if (day.size() != 10) continue;
                const skinjson::Value& arr = plans->items[i];
                if (arr.type != skinjson::Value::JArray) continue;
                std::vector<WbTask> list;
                for (const skinjson::Value& t : arr.items) {
                    if (t.type != skinjson::Value::JObject) continue;
                    WbTask task;
                    task.text = wbStr(t.get("text"));
                    task.done = wbBool(t.get("done"), false);
                    list.push_back(task);
                }
                if (!list.empty()) d.plans[day] = list;
            }
        }
    }
    d.planSelected = wbStr(root.get("planSelected"));
    d.planToday = wbStr(root.get("planToday"));

    // 旧版本是「单日 tasks 数组 + planDay」，这里迁移到当天，别丢用户数据
    if (d.plans.empty()) {
        const skinjson::Value* tasks = root.get("tasks");
        if (tasks && tasks->type == skinjson::Value::JArray && !tasks->items.empty()) {
            std::vector<WbTask> legacy;
            for (const skinjson::Value& t : tasks->items) {
                if (t.type != skinjson::Value::JObject) continue;
                WbTask task;
                task.text = wbStr(t.get("text"));
                task.done = wbBool(t.get("done"), false);
                legacy.push_back(task);
            }
            std::wstring day = wbStr(root.get("planDay"));
            if (day.size() != 10) day = wbTodayString();
            if (!legacy.empty()) d.plans[day] = legacy;
        }
    }
    if (d.planToday.size() != 10) d.planToday = wbTodayString();
    if (d.planSelected.size() != 10) d.planSelected = d.planToday;

    if (const skinjson::Value* sv = root.get("settings")) {
        if (sv->type == skinjson::Value::JObject) {
            WbSettings& s = d.s;
            s.offworkMin   = wbClamp(wbInt(sv->get("offworkMin"), s.offworkMin), 0, 1439);
            s.workStartMin = wbClamp(wbInt(sv->get("workStartMin"), s.workStartMin), 0, 1439);
            s.offworkOn    = wbBool(sv->get("offworkOn"), s.offworkOn);
            s.pomoWork     = wbClamp(wbInt(sv->get("pomoWork"), s.pomoWork), 1, 120);
            s.pomoBreak    = wbClamp(wbInt(sv->get("pomoBreak"), s.pomoBreak), 1, 60);
            s.pomoLong     = wbClamp(wbInt(sv->get("pomoLong"), s.pomoLong), 1, 90);
            s.pomoEvery    = wbClamp(wbInt(sv->get("pomoEvery"), s.pomoEvery), 2, 8);
            s.remindOn     = wbBool(sv->get("remindOn"), s.remindOn);
            s.remindMin    = wbClamp(wbInt(sv->get("remindMin"), s.remindMin), 5, 240);
            s.follow       = wbBool(sv->get("follow"), s.follow);
            s.panelX       = wbInt(sv->get("panelX"), s.panelX);
            s.panelY       = wbInt(sv->get("panelY"), s.panelY);
            s.tab          = wbClamp(wbInt(sv->get("tab"), s.tab), 0, 2);
        }
    }
}

// 跨天：任务各自留在所属日期（明天照样能看到今天的记录），只把「今天」标记和选中日跟进
inline bool wbRollPlanDay(WbData& d) {
    const std::wstring today = wbTodayString();
    if (d.planToday == today) return false;
    const std::wstring oldToday = d.planToday;
    d.planToday = today;
    if (d.planSelected.empty() || d.planSelected == oldToday) d.planSelected = today;
    d.dirty = true;
    return true;
}

// -----------------------------------------------------------------------------
// 配色
// -----------------------------------------------------------------------------
struct WbPalette {
    Gdiplus::Color bg;
    Gdiplus::Color card;
    Gdiplus::Color cardHover;
    Gdiplus::Color border;
    Gdiplus::Color text;
    Gdiplus::Color sub;
    Gdiplus::Color accent;
    Gdiplus::Color accentSoft;
    Gdiplus::Color track;
    Gdiplus::Color trackOn;
    Gdiplus::Color green;
    Gdiplus::Color amber;
    Gdiplus::Color red;
    Gdiplus::Color notes[5];
    Gdiplus::Color noteInk[5];
};

inline const WbPalette& wbPalette(bool dark) {
    static WbPalette light, darkP;
    static bool init = false;
    if (!init) {
        init = true;
        light.bg         = Gdiplus::Color(255, 250, 250, 251);
        light.card       = Gdiplus::Color(255, 255, 255, 255);
        light.cardHover  = Gdiplus::Color(255, 246, 246, 249);
        light.border     = Gdiplus::Color(255, 230, 230, 236);
        light.text       = Gdiplus::Color(255, 26, 26, 30);
        light.sub        = Gdiplus::Color(255, 122, 122, 130);
        light.accent     = Gdiplus::Color(255, 232, 150, 78);
        light.accentSoft = Gdiplus::Color(255, 253, 240, 224);
        light.track      = Gdiplus::Color(255, 236, 236, 241);
        light.trackOn    = Gdiplus::Color(255, 232, 150, 78);
        light.green      = Gdiplus::Color(255, 74, 189, 126);
        light.amber      = Gdiplus::Color(255, 236, 173, 62);
        light.red        = Gdiplus::Color(255, 226, 91, 84);
        light.notes[0]   = Gdiplus::Color(255, 255, 246, 214);
        light.notes[1]   = Gdiplus::Color(255, 226, 243, 255);
        light.notes[2]   = Gdiplus::Color(255, 255, 231, 233);
        light.notes[3]   = Gdiplus::Color(255, 228, 247, 233);
        light.notes[4]   = Gdiplus::Color(255, 240, 236, 255);
        for (int i = 0; i < 5; ++i) light.noteInk[i] = Gdiplus::Color(255, 52, 48, 44);

        darkP.bg         = Gdiplus::Color(255, 24, 24, 27);
        darkP.card       = Gdiplus::Color(255, 33, 33, 37);
        darkP.cardHover  = Gdiplus::Color(255, 40, 40, 45);
        darkP.border     = Gdiplus::Color(255, 52, 52, 59);
        darkP.text       = Gdiplus::Color(255, 240, 240, 244);
        darkP.sub        = Gdiplus::Color(255, 148, 148, 157);
        darkP.accent     = Gdiplus::Color(255, 240, 168, 96);
        darkP.accentSoft = Gdiplus::Color(255, 58, 46, 32);
        darkP.track      = Gdiplus::Color(255, 46, 46, 52);
        darkP.trackOn    = Gdiplus::Color(255, 240, 168, 96);
        darkP.green      = Gdiplus::Color(255, 84, 199, 138);
        darkP.amber      = Gdiplus::Color(255, 240, 184, 76);
        darkP.red        = Gdiplus::Color(255, 238, 106, 98);
        darkP.notes[0]   = Gdiplus::Color(255, 64, 57, 34);
        darkP.notes[1]   = Gdiplus::Color(255, 32, 52, 66);
        darkP.notes[2]   = Gdiplus::Color(255, 62, 42, 46);
        darkP.notes[3]   = Gdiplus::Color(255, 36, 58, 46);
        darkP.notes[4]   = Gdiplus::Color(255, 48, 44, 66);
        for (int i = 0; i < 5; ++i) darkP.noteInk[i] = Gdiplus::Color(255, 238, 236, 232);
    }
    return dark ? darkP : light;
}

// -----------------------------------------------------------------------------
// GDI+ 绘制小工具
// -----------------------------------------------------------------------------
inline void wbRoundRect(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r) {
    float d = std::min(r * 2.0f, std::min(w, h));
    if (d <= 0.6f) { path.AddRectangle(Gdiplus::RectF(x, y, w, h)); return; }
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

inline Gdiplus::Font* wbFont(int px, bool bold) {
    static std::map<int, Gdiplus::Font*> cache;
    int key = px * 2 + (bold ? 1 : 0);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    static Gdiplus::FontFamily yahei(L"Microsoft YaHei UI");
    static Gdiplus::FontFamily segoe(L"Segoe UI");
    static const Gdiplus::FontFamily* chosen = &yahei;
    static bool probed = false;
    if (!probed) {
        probed = true;
        if (!yahei.IsAvailable()) chosen = segoe.IsAvailable() ? &segoe : Gdiplus::FontFamily::GenericSansSerif();
    }
    float size = (float)px;
    Gdiplus::Font* f = new Gdiplus::Font(chosen, size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular,
                                         Gdiplus::UnitPixel);
    if (f->GetLastStatus() != Gdiplus::Ok) {
        delete f;
        f = new Gdiplus::Font(Gdiplus::FontFamily::GenericSansSerif(), size,
                              bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    }
    cache[key] = f;
    return f;
}

inline void wbDrawText(Gdiplus::Graphics& g, const std::wstring& s, int px, bool bold,
                       Gdiplus::Color color, const Gdiplus::RectF& box,
                       Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear,
                       bool ellipsis = false, bool wrap = false) {
    if (s.empty()) return;
    Gdiplus::Font* f = wbFont(px, bold);
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(align);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    fmt.SetTrimming(ellipsis ? Gdiplus::StringTrimmingEllipsisCharacter : Gdiplus::StringTrimmingNone);
    fmt.SetFormatFlags(wrap ? 0 : Gdiplus::StringFormatFlagsNoWrap);
    Gdiplus::SolidBrush br(color);
    g.DrawString(s.c_str(), (INT)s.size(), f, box, &fmt, &br);
}

// 返回文本单行宽度
inline float wbTextWidth(Gdiplus::Graphics& g, const std::wstring& s, int px, bool bold) {
    Gdiplus::Font* f = wbFont(px, bold);
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
    Gdiplus::RectF box(0, 0, 4000, 200), out;
    g.MeasureString(s.c_str(), (INT)s.size(), f, box, &fmt, &out);
    return out.Width;
}

inline void wbFillRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r, Gdiplus::Color c) {
    if (w <= 0 || h <= 0) return;
    Gdiplus::GraphicsPath p;
    wbRoundRect(p, x, y, w, h, r);
    Gdiplus::SolidBrush br(c);
    g.FillPath(&br, &p);
}

inline void wbStrokeRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r,
                          Gdiplus::Color c, float width = 1.0f) {
    if (w <= 0 || h <= 0) return;
    Gdiplus::GraphicsPath p;
    wbRoundRect(p, x, y, w, h, r);
    Gdiplus::Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

inline void wbDashedRound(Gdiplus::Graphics& g, float x, float y, float w, float h, float r, Gdiplus::Color c) {
    if (w <= 0 || h <= 0) return;
    Gdiplus::GraphicsPath p;
    wbRoundRect(p, x, y, w, h, r);
    Gdiplus::Pen pen(c, 1.2f);
    pen.SetDashStyle(Gdiplus::DashStyleDash);
    g.DrawPath(&pen, &p);
}

// 5 瓣小番茄图标（也用作完成的小勾底座）
inline void wbDrawTomato(Gdiplus::Graphics& g, float cx, float cy, float r, Gdiplus::Color body, Gdiplus::Color leaf) {
    Gdiplus::SolidBrush b(body);
    g.FillEllipse(&b, cx - r, cy - r * 0.86f, r * 2, r * 1.72f);
    Gdiplus::SolidBrush l(leaf);
    Gdiplus::RectF stem(cx - r * 0.55f, cy - r * 1.16f, r * 1.1f, r * 0.62f);
    g.FillEllipse(&l, stem);
    g.FillRectangle(&l, cx - r * 0.09f, cy - r * 1.4f, r * 0.18f, r * 0.36f);
}

// 勾选标记
inline void wbDrawCheck(Gdiplus::Graphics& g, float cx, float cy, float s, Gdiplus::Color c, float width = 2.0f) {
    Gdiplus::Pen pen(c, width);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    Gdiplus::PointF pts[3] = {
        Gdiplus::PointF(cx - s * 0.5f, cy + s * 0.02f),
        Gdiplus::PointF(cx - s * 0.12f, cy + s * 0.42f),
        Gdiplus::PointF(cx + s * 0.52f, cy - s * 0.38f)
    };
    g.DrawLines(&pen, pts, 3);
}

// -----------------------------------------------------------------------------
// 面板窗口
// -----------------------------------------------------------------------------
static constexpr float WB_W = 356.0f;
static constexpr float WB_H = 560.0f;
static constexpr float WB_PAD = 16.0f;
static constexpr int WB_HIT_DRAG = 1;

struct WbHit {
    int id;
    Gdiplus::RectF rc;
};

struct WbPanel {
    AppState* app = nullptr;
    HWND hwnd = nullptr;
    float k = 1.0f;
    bool dark = false;
    WbData data;

    // 子控件
    HFONT editFont = nullptr;
    std::vector<HWND> noteEdits;
    HWND taskEdit = nullptr;
    bool syncing = false;     // layout 正在回写控件文字，别把它当成用户输入

    // 交互
    std::vector<WbHit> hits;
    std::vector<Gdiplus::RectF> noteCards;
    int hoverId = 0;
    float scrollNotes = 0.0f, scrollTasks = 0.0f;
    float maxScrollNotes = 0.0f, maxScrollTasks = 0.0f;
    int planWeekOffset = 0; // 0 = 本周，-1 = 上周，+1 = 下周
    bool trackingLeave = false;
    bool userClosed = false;   // 用户主动收起（别被 tick 自动弹回来）

    // 番茄钟运行时
    int pomoPhase = 0;   // 0 = 空闲/待开始, 1 = 专注, 2 = 短休息, 3 = 长休息
    bool pomoRunning = false;
    double pomoRemain = 0.0;
    int pomoDone = 0;
    bool pomoGear = false;

    // 提醒运行时
    double nextRemind = 0.0;
    int remindIdx = 0;
    double lastTick = 0.0;
    double lastPaintSecond = -1.0;

    // 保存节流
    double saveDue = 0.0;

    void markDirty();
    void flushSave(bool force);
    std::wstring T(const wchar_t* zh, const wchar_t* eng) const {
        return en() ? std::wstring(eng) : std::wstring(zh);
    }
    // 1.6.3 起语言是 settings.language（0 中文 / 1 English / 2 Русский）。
    // 工作台目前只做了中英，俄语先用英文兜底（已在 PRODUCT_PROGRESS 记待办）。
    bool en() const { return app && app->settings.language != 0; }

    void open(int tab);
    void showTab(int t);
    void close();

    void computeLayout();
    void paint();
    void paintNotes(Gdiplus::Graphics& g);
    void paintPlan(Gdiplus::Graphics& g);
    void paintTimer(Gdiplus::Graphics& g);
    void paintHeader(Gdiplus::Graphics& g);

    void ensureEdits();
    void placeEdits();
    void pullEditTexts();
    void syncEditTexts();

    void onClick(const Gdiplus::RectF& rc, int id);
    int hitTest(float x, float y) const;


    void addNote();
    void submitTask();
    void startPausePomodoro();
    void resetPomodoro();
    void advancePomodoroPhase();
    void fireReminder();
    void nudgeCat(int strength);
    void layoutFollowPosition();
    void tick();

    // 计划表：一周视图
    std::wstring viewWeekStart() const;
    std::wstring& selectedDay();
    std::vector<WbTask>& selectedTasks();
    void selectDay(const std::wstring& day);
    void shiftWeek(int weeks);
    void updateTaskCue();
};

static WbPanel* g_wb = nullptr;
static WNDPROC g_wbPrevEditProc = nullptr;
inline LRESULT CALLBACK wbEditSubclassProc(HWND, UINT, WPARAM, LPARAM);

// 给原生 EDIT 装一个小钩子：计划页回车提交、Esc 收起面板
inline void wbHookEdit(HWND edit) {
    if (!edit) return;
    if (!g_wbPrevEditProc) {
        g_wbPrevEditProc = (WNDPROC)(void*)SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)wbEditSubclassProc);
    } else {
        SetWindowLongPtrW(edit, GWLP_WNDPROC, (LONG_PTR)wbEditSubclassProc);
    }
}

// 面板用到的延时加载 API（避免为 SetWindowTheme / Dwm 增加链接依赖）
inline void wbSetWindowTheme(HWND hwnd, const wchar_t* a, const wchar_t* b) {
    using Fn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
    static Fn fn = nullptr;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        if (HMODULE mod = LoadLibraryW(L"uxtheme.dll")) {
            fn = (Fn)(void*)GetProcAddress(mod, "SetWindowTheme");
        }
    }
    if (fn) fn(hwnd, a, b);
}

// 编辑框颜色
inline HBRUSH wbBrushForColor(int colorIndex, bool dark) {
    static HBRUSH lightBrushes[5] = {};
    static HBRUSH darkBrushes[5] = {};
    int i = wbClamp(colorIndex, 0, 4);
    if (dark) {
        if (!darkBrushes[i]) {
            const WbPalette& p = wbPalette(true);
            darkBrushes[i] = CreateSolidBrush(RGB(p.notes[i].GetR(), p.notes[i].GetG(), p.notes[i].GetB()));
        }
        return darkBrushes[i];
    }
    if (!lightBrushes[i]) {
        const WbPalette& p = wbPalette(false);
        lightBrushes[i] = CreateSolidBrush(RGB(p.notes[i].GetR(), p.notes[i].GetG(), p.notes[i].GetB()));
    }
    return lightBrushes[i];
}

inline HBRUSH wbCardBrush(bool dark) {
    static HBRUSH lb = nullptr, db = nullptr;
    if (dark) {
        if (!db) { const WbPalette& p = wbPalette(true);  db = CreateSolidBrush(RGB(p.card.GetR(),  p.card.GetG(),  p.card.GetB())); }
        return db;
    }
    if (!lb) { const WbPalette& p = wbPalette(false); lb = CreateSolidBrush(RGB(p.card.GetR(), p.card.GetG(), p.card.GetB())); }
    return lb;
}

// -----------------------------------------------------------------------------
// 布局
// -----------------------------------------------------------------------------
void WbPanel::computeLayout() {
    hits.clear();
    noteCards.clear();
    const float W = WB_W, H = WB_H;

    // 头部按钮
    WbHit closeHit; closeHit.id = 171; closeHit.rc = Gdiplus::RectF(W - 38, 13, 26, 26);
    WbHit followHit; followHit.id = 170; followHit.rc = Gdiplus::RectF(W - 104, 14, 58, 24);
    WbHit dragHit; dragHit.id = WB_HIT_DRAG; dragHit.rc = Gdiplus::RectF(0, 0, W, 50);
    hits.push_back(closeHit);
    hits.push_back(followHit);
    hits.push_back(dragHit);

    // 三个标签
    float tabY = 54.0f, tabW = (W - 2 * WB_PAD) / 3.0f, tabH = 30.0f;
    for (int i = 0; i < 3; ++i) {
        WbHit h; h.id = 10 + i;
        h.rc = Gdiplus::RectF(WB_PAD + tabW * i, tabY, tabW, tabH);
        hits.push_back(h);
    }

    if (data.s.tab == 0) {
        // 便签
        WbHit add; add.id = 30; add.rc = Gdiplus::RectF(W - WB_PAD - 74, 90, 74, 22);
        hits.push_back(add);

        const float cardH = 84.0f, gap = 8.0f;
        float y = 118.0f - scrollNotes;
        for (size_t i = 0; i < data.notes.size(); ++i) {
            Gdiplus::RectF rc(WB_PAD, y, W - 2 * WB_PAD, cardH);
            noteCards.push_back(rc);
            WbHit del; del.id = 40 + (int)i;
            del.rc = Gdiplus::RectF(rc.X + rc.Width - 28, rc.Y + 8, 20, 20);
            hits.push_back(del);
            y += cardH + gap;
        }
        float contentBottom = 118.0f + (float)data.notes.size() * (cardH + gap);
        maxScrollNotes = std::max(0.0f, contentBottom - (H - 20.0f));
    } else if (data.s.tab == 1) {
        // 计划：一周条 + 选中日的任务列表
        float addY = H - 52.0f;
        WbHit add; add.id = 300; add.rc = Gdiplus::RectF(W - WB_PAD - 30, addY, 30, 30);
        hits.push_back(add);

        WbHit prev; prev.id = 510; prev.rc = Gdiplus::RectF(250, 86, 20, 20);
        hits.push_back(prev);
        WbHit next; next.id = 511; next.rc = Gdiplus::RectF(274, 86, 20, 20);
        hits.push_back(next);
        WbHit todayBtn; todayBtn.id = 512; todayBtn.rc = Gdiplus::RectF(300, 86, 38, 20);
        hits.push_back(todayBtn);

        const float cellW = 42.0f, cellGap = 5.0f, cellY = 112.0f, cellH = 44.0f;
        for (int i = 0; i < 7; ++i) {
            WbHit cell; cell.id = 500 + i;
            cell.rc = Gdiplus::RectF(WB_PAD + i * (cellW + cellGap), cellY, cellW, cellH);
            hits.push_back(cell);
        }

        const std::vector<WbTask>& tasks = data.plans.count(selectedDay()) ? data.plans.at(selectedDay()) : std::vector<WbTask>();
        const float rowH = 38.0f;
        float y = 196.0f - scrollTasks;
        for (size_t i = 0; i < tasks.size(); ++i) {
            WbHit row; row.id = 1000 + (int)i;
            row.rc = Gdiplus::RectF(WB_PAD, y, W - 2 * WB_PAD - 56, rowH);
            hits.push_back(row);
            WbHit del; del.id = 2000 + (int)i;
            del.rc = Gdiplus::RectF(W - WB_PAD - 30, y + 7, 24, 24);
            hits.push_back(del);
            y += rowH;
        }
        float contentBottom = 196.0f + (float)tasks.size() * rowH;
        maxScrollTasks = std::max(0.0f, contentBottom - (addY - 10.0f));
    } else {
        // 计时
        auto add = [&](int id, float x, float y, float w, float h) {
            WbHit h2; h2.id = id; h2.rc = Gdiplus::RectF(x, y, w, h);
            hits.push_back(h2);
        };
        // 下班卡：−/＋ 15 分钟
        add(400, W - WB_PAD - 56, 150, 24, 18);
        add(401, W - WB_PAD - 28, 150, 24, 18);
        // 番茄钟
        add(140, 152, 292, 96, 34);   // 开始/暂停
        add(141, 152, 332, 96, 24);   // 重置
        add(142, 306, 222, 22, 22);   // 齿轮
        if (pomoGear) {
            add(150, 176, 372, 18, 18); add(151, 206, 372, 18, 18);
            add(152, 260, 372, 18, 18); add(153, 290, 372, 18, 18);
            add(154, 176, 402, 18, 18); add(155, 206, 402, 18, 18);
            add(156, 260, 402, 18, 18); add(157, 290, 402, 18, 18);
        }
        // 提醒
        add(160, 294, 464, 40, 22);
        add(161, 268, 504, 20, 20);
        add(162, 292, 504, 20, 20);
        add(163, 224, 504, 40, 20);
    }
}

// -----------------------------------------------------------------------------
// 子控件
// -----------------------------------------------------------------------------
void WbPanel::ensureEdits() {
    if (!hwnd) return;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!editFont) {
        editFont = CreateFontW(-(int)std::lround(12.5f * k), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    }
    // 便签：每张一个多行 EDIT
    while (noteEdits.size() < data.notes.size()) {
        HWND e = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
            0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)(900 + noteEdits.size()), inst, nullptr);
        if (!e) return;
        SendMessageW(e, WM_SETFONT, (WPARAM)editFont, TRUE);
        SendMessageW(e, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
        wbSetWindowTheme(e, L"", L"");
        wbHookEdit(e);
        noteEdits.push_back(e);
    }
    while (noteEdits.size() > data.notes.size()) {
        DestroyWindow(noteEdits.back());
        noteEdits.pop_back();
    }
    if (!taskEdit) {
        taskEdit = CreateWindowExW(0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)999, inst, nullptr);
        if (taskEdit) {
            SendMessageW(taskEdit, WM_SETFONT, (WPARAM)editFont, TRUE);
            SendMessageW(taskEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
            wbSetWindowTheme(taskEdit, L"", L"");
            wbHookEdit(taskEdit);
            updateTaskCue();
        }
    }
}

void WbPanel::syncEditTexts() {
    if (!hwnd) return;
    syncing = true;
    for (size_t i = 0; i < noteEdits.size() && i < data.notes.size(); ++i) {
        wchar_t buf[4096] = {};
        GetWindowTextW(noteEdits[i], buf, 4096);
        if (data.notes[i].text != buf) SetWindowTextW(noteEdits[i], data.notes[i].text.c_str());
    }
    syncing = false;
}

void WbPanel::placeEdits() {
    if (!hwnd) return;
    float y0 = 118.0f;
    float viewTop = 112.0f, viewBottom = WB_H - 18.0f;
    bool notesTab = (data.s.tab == 0);
    for (size_t i = 0; i < noteEdits.size(); ++i) {
        float cardTop = y0 + (float)i * (84.0f + 8.0f) - scrollNotes;
        if (!notesTab || cardTop + 84.0f <= viewTop || cardTop >= viewBottom) {
            ShowWindow(noteEdits[i], SW_HIDE);
            continue;
        }
        ShowWindow(noteEdits[i], SW_SHOW);
        int ex = (int)std::lround((WB_PAD + 14.0f) * k);
        int ey = (int)std::lround((cardTop + 12.0f) * k);
        int ew = (int)std::lround((WB_W - 2 * WB_PAD - 50.0f) * k);
        int eh = (int)std::lround(60.0f * k);
        SetWindowPos(noteEdits[i], HWND_TOP, ex, ey, ew, eh, SWP_NOACTIVATE);
    }
    if (taskEdit) {
        if (data.s.tab == 1) {
            ShowWindow(taskEdit, SW_SHOW);
            int ex = (int)std::lround((WB_PAD + 10.0f) * k);
            int ey = (int)std::lround((WB_H - 52.0f + 7.0f) * k);
            int ew = (int)std::lround((WB_W - 2 * WB_PAD - 48.0f) * k);
            int eh = (int)std::lround(22.0f * k);
            SetWindowPos(taskEdit, HWND_TOP, ex, ey, ew, eh, SWP_NOACTIVATE);
        } else {
            ShowWindow(taskEdit, SW_HIDE);
        }
    }
}

// 兜底把 EDIT 里的文字同步回数据模型：原生 EDIT 在被 SetWindowText / 输入法组合时
// 不一定每次都发 EN_CHANGE，定时拉一次最稳。
void WbPanel::pullEditTexts() {
    if (!hwnd) return;
    for (size_t i = 0; i < noteEdits.size() && i < data.notes.size(); ++i) {
        if (!IsWindowVisible(noteEdits[i])) continue;
        int len = GetWindowTextLengthW(noteEdits[i]);
        std::wstring txt;
        if (len > 0) {
            std::vector<wchar_t> buf((size_t)len + 1, 0);
            GetWindowTextW(noteEdits[i], buf.data(), len + 1);
            txt.assign(buf.data(), (size_t)len);
        }
        if (data.notes[i].text != txt) {
            data.notes[i].text = txt;
            markDirty();
        }
    }
}


// -----------------------------------------------------------------------------
// 绘制
// -----------------------------------------------------------------------------
void WbPanel::paintHeader(Gdiplus::Graphics& g) {
    const WbPalette& p = wbPalette(dark);
    wbDrawText(g, T(L"猫猫工作台", L"Cat Workbench"), 15, true, p.text, Gdiplus::RectF(WB_PAD, 6, 170, 24));
    wbDrawText(g, T(L"贴在猫咪身边的小工作台", L"Your little desk, right next to the cat"), 10,
               false, p.sub, Gdiplus::RectF(WB_PAD, 28, 220, 14));

    // 跟随 / 悬浮 切换
    Gdiplus::RectF fr(WB_W - 104, 14, 58, 24);
    bool hot = hoverId == 170;
    wbFillRound(g, fr.X, fr.Y, fr.Width, fr.Height, 8.0f,
                data.s.follow ? (dark ? Gdiplus::Color(255, 56, 48, 34) : Gdiplus::Color(255, 253, 240, 224))
                              : (hot ? p.cardHover : p.track));
    wbStrokeRound(g, fr.X, fr.Y, fr.Width, fr.Height, 8.0f, data.s.follow ? p.accent : p.border, 1.0f);
    wbDrawText(g, data.s.follow ? T(L"跟随", L"Follow") : T(L"悬浮", L"Free"), 10, false,
               data.s.follow ? p.accent : p.sub, fr, Gdiplus::StringAlignmentCenter);

    // 关闭
    Gdiplus::RectF cr(WB_W - 38, 13, 26, 26);
    if (hoverId == 171) wbFillRound(g, cr.X, cr.Y, cr.Width, cr.Height, 8.0f, p.cardHover);
    Gdiplus::Pen pen(hoverId == 171 ? p.text : p.sub, 1.6f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    float cx = cr.X + 13, cy = cr.Y + 13;
    g.DrawLine(&pen, cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f);
    g.DrawLine(&pen, cx + 4.5f, cy - 4.5f, cx - 4.5f, cy + 4.5f);

    // 标签条
    float tabY = 54.0f, tabW = (WB_W - 2 * WB_PAD) / 3.0f, tabH = 30.0f;
    wbFillRound(g, WB_PAD, tabY, tabW * 3, tabH, 9.0f, p.track);
    const wchar_t* labels[3] = { L"便签", L"计划", L"计时" };
    const wchar_t* labelsEn[3] = { L"Notes", L"Plan", L"Timer" };
    for (int i = 0; i < 3; ++i) {
        Gdiplus::RectF rc(WB_PAD + tabW * i, tabY, tabW, tabH);
        if (data.s.tab == i) {
            wbFillRound(g, rc.X + 2, rc.Y + 2, rc.Width - 4, rc.Height - 4, 7.5f, p.card);
            wbStrokeRound(g, rc.X + 2, rc.Y + 2, rc.Width - 4, rc.Height - 4, 7.5f, p.border, 1.0f);
        }
        wbDrawText(g, en() ? labelsEn[i] : labels[i], 11, data.s.tab == i,
                   data.s.tab == i ? p.text : p.sub, rc, Gdiplus::StringAlignmentCenter);
    }
}

void WbPanel::paintNotes(Gdiplus::Graphics& g) {
    const WbPalette& p = wbPalette(dark);
    wbDrawText(g, T(L"便利贴", L"Sticky notes"), 11, true, p.sub, Gdiplus::RectF(WB_PAD, 90, 100, 22));
    wbDrawText(g, T(L"＋ 新建便签", L"+ New note"), 10.5f == 0 ? 11 : 11, true,
               hoverId == 30 ? p.text : p.accent, Gdiplus::RectF(WB_W - WB_PAD - 74, 90, 74, 22),
               Gdiplus::StringAlignmentFar);

    if (data.notes.empty()) {
        Gdiplus::RectF rc(WB_PAD, 118, WB_W - 2 * WB_PAD, 92);
        wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 10.0f, dark ? Gdiplus::Color(255, 30, 30, 34) : Gdiplus::Color(255, 252, 252, 253));
        wbDashedRound(g, rc.X, rc.Y, rc.Width, rc.Height, 10.0f, p.border);
        wbDrawText(g, T(L"点右上角「＋ 新建便签」写点什么吧", L"Tap “+ New note” to scribble something"), 10,
                   false, p.sub, rc, Gdiplus::StringAlignmentCenter);
        return;
    }

    for (size_t i = 0; i < noteCards.size(); ++i) {
        Gdiplus::RectF rc = noteCards[i];
        if (rc.Y + rc.Height < 112 || rc.Y > WB_H) continue;
        int colorIdx = wbClamp(data.notes[i].color, 0, 4);
        wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 10.0f, p.notes[colorIdx]);
        Gdiplus::SolidBrush accentBar(Gdiplus::Color(90, p.accent.GetR(), p.accent.GetG(), p.accent.GetB()));
        g.FillRectangle(&accentBar, rc.X + 2, rc.Y + 10, 3.0f, rc.Height - 20);

        // 删除按钮
        Gdiplus::RectF del(rc.X + rc.Width - 28, rc.Y + 8, 20, 20);
        if (hoverId == 40 + (int)i) wbFillRound(g, del.X, del.Y, del.Width, del.Height, 6.0f, Gdiplus::Color(40, 0, 0, 0));
        Gdiplus::Pen pen(Gdiplus::Color(150, 90, 80, 70), 1.4f);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        float cx = del.X + 10, cy = del.Y + 10;
        g.DrawLine(&pen, cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f);
        g.DrawLine(&pen, cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f);
    }
}

void WbPanel::paintPlan(Gdiplus::Graphics& g) {
    const WbPalette& p = wbPalette(dark);
    const bool eng = en();
    const std::wstring today = wbTodayString();
    const std::wstring sel = selectedDay();
    const std::wstring weekStart = viewWeekStart();

    // ===== 顶部：本周区间 + 翻周 / 回今天 =====
    {
        const std::wstring weekEnd = wbDateAddDays(weekStart, 6);
        SYSTEMTIME a = wbDateToSys(weekStart), b = wbDateToSys(weekEnd);
        std::wstring range = wbFmt(L"%d/%d - %d/%d", (int)a.wMonth, (int)a.wDay, (int)b.wMonth, (int)b.wDay);
        std::wstring label;
        if (planWeekOffset == 0) label = T(L"本周", L"This week");
        else if (planWeekOffset == -1) label = T(L"上周", L"Last week");
        else if (planWeekOffset == 1) label = T(L"下周", L"Next week");
        else label = range;
        wbDrawText(g, label, 11, true, p.text, Gdiplus::RectF(WB_PAD, 86, 96, 20));
        if (label != range) {
            wbDrawText(g, range, 9.5f, false, p.sub, Gdiplus::RectF(WB_PAD + 92, 86, 140, 20));
        }

        auto navBtn = [&](Gdiplus::RectF rc, const wchar_t* glyph, int id, bool wide) {
            bool hot = hoverId == id;
            wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 6.0f,
                        hot ? p.cardHover : (dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 246, 246, 249)));
            wbDrawText(g, glyph, wide ? 9.5f : 13, true, hot ? p.accent : p.sub, rc,
                       Gdiplus::StringAlignmentCenter);
        };
        navBtn(Gdiplus::RectF(250, 86, 20, 20), L"‹", 510, false);
        navBtn(Gdiplus::RectF(274, 86, 20, 20), L"›", 511, false);
        navBtn(Gdiplus::RectF(300, 86, 38, 20), T(L"今天", L"Today").c_str(), 512, true);
    }

    // ===== 一周 7 天 =====
    {
        const float cellW = 42.0f, cellGap = 5.0f, cellY = 112.0f, cellH = 44.0f;
        for (int i = 0; i < 7; ++i) {
            const std::wstring day = wbDateAddDays(weekStart, i);
            SYSTEMTIME st = wbDateToSys(day);
            const bool isToday = (day == today);
            const bool isSel = (day == sel);
            bool hasTasks = false, allDone = true;
            int n = 0, doneN = 0;
            auto it = data.plans.find(day);
            if (it != data.plans.end()) {
                for (const WbTask& t : it->second) { ++n; if (t.done) ++doneN; else allDone = false; }
                hasTasks = n > 0;
            }
            Gdiplus::RectF rc(WB_PAD + i * (cellW + cellGap), cellY, cellW, cellH);
            Gdiplus::Color bg = p.card;
            if (isSel) bg = p.accent;
            else if (isToday) bg = dark ? Gdiplus::Color(255, 52, 46, 38) : p.accentSoft;
            wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 9.0f, bg);
            wbStrokeRound(g, rc.X, rc.Y, rc.Width, rc.Height, 9.0f,
                          isSel ? p.accent : (isToday ? p.accent : p.border), 1.0f);

            Gdiplus::Color numCol = isSel ? Gdiplus::Color(255, 255, 255, 255) : (isToday ? p.accent : p.text);
            Gdiplus::Color wkCol = isSel ? Gdiplus::Color(230, 255, 255, 255) : p.sub;
            wbDrawText(g, wbWeekdayShort(day, eng), 9, false, wkCol,
                       Gdiplus::RectF(rc.X, rc.Y + 5, rc.Width, 12), Gdiplus::StringAlignmentCenter);
            wbDrawText(g, wbFmt(L"%d", (int)st.wDay), 13, true, numCol,
                       Gdiplus::RectF(rc.X, rc.Y + 16, rc.Width, 18), Gdiplus::StringAlignmentCenter);
            if (hasTasks) {
                Gdiplus::Color dot = isSel ? Gdiplus::Color(255, 255, 255, 255)
                                          : (allDone ? p.green : p.accent);
                int dots = std::min(n, 3);
                float totalW = dots * 5.0f - 2.0f;
                for (int d = 0; d < dots; ++d) {
                    Gdiplus::SolidBrush db(dot);
                    g.FillEllipse(&db, rc.X + (rc.Width - totalW) / 2 + d * 5.0f, rc.Y + rc.Height - 9.0f, 3.0f, 3.0f);
                }
            }
        }
    }

    // ===== 选中日的任务 =====
    const std::vector<WbTask> emptyList;
    auto itSel = data.plans.find(sel);
    const std::vector<WbTask>& tasks = (itSel != data.plans.end()) ? itSel->second : emptyList;
    int total = (int)tasks.size(), done = 0;
    for (const WbTask& t : tasks) if (t.done) ++done;

    {
        std::wstring title = wbMonthDayText(sel, eng) + L" · " + wbWeekdayShort(sel, eng);
        if (sel == today) title += eng ? L" · Today" : L" · 今天";
        wbDrawText(g, title, 11, true, p.text, Gdiplus::RectF(WB_PAD, 164, 220, 18));
        std::wstring progress = wbFmt(L"%d/%d", done, total);
        wbDrawText(g, progress, 11, true, total > 0 && done == total ? p.green : p.sub,
                   Gdiplus::RectF(WB_W - WB_PAD - 80, 164, 80, 18), Gdiplus::StringAlignmentFar);
    }

    // 进度条
    {
        float barY = 184.0f, barW = WB_W - 2 * WB_PAD;
        wbFillRound(g, WB_PAD, barY, barW, 5.0f, 2.5f, p.track);
        float ratio = total > 0 ? (float)done / (float)total : 0.0f;
        if (ratio > 0) wbFillRound(g, WB_PAD, barY, std::max(5.0f, barW * ratio), 5.0f, 2.5f,
                                   total > 0 && done == total ? p.green : p.accent);
    }

    if (tasks.empty()) {
        std::wstring hint = (sel == today)
            ? T(L"今天还没有任务，在下面写一条吧", L"No tasks yet — add one below")
            : T(L"这一天还没有任务", L"Nothing planned on this day");
        wbDrawText(g, hint, 10, false, p.sub, Gdiplus::RectF(WB_PAD, 220, WB_W - 2 * WB_PAD, 24),
                   Gdiplus::StringAlignmentCenter);
    }

    for (size_t i = 0; i < tasks.size(); ++i) {
        float y = 196.0f + (float)i * 38.0f - scrollTasks;
        if (y + 38.0f < 190 || y > WB_H - 60) continue;
        const WbTask& t = tasks[i];
        bool hot = hoverId == 1000 + (int)i;

        // 复选框
        float bx = WB_PAD + 2, by = y + 9, bs = 18;
        if (t.done) {
            wbFillRound(g, bx, by, bs, bs, 6.0f, p.green);
            wbDrawCheck(g, bx + bs / 2, by + bs / 2, bs * 0.62f, Gdiplus::Color(255, 255, 255, 255), 2.2f);
        } else {
            wbStrokeRound(g, bx, by, bs, bs, 6.0f, hot ? p.accent : (dark ? Gdiplus::Color(255, 82, 82, 92) : Gdiplus::Color(255, 204, 204, 214)), 1.4f);
        }

        // 文本（完成时划线）
        Gdiplus::RectF trc(bx + bs + 10, y + 8, WB_W - (bx + bs + 10) - WB_PAD - 46, 22);
        wbDrawText(g, t.text, 12, false, t.done ? p.sub : p.text, trc,
                   Gdiplus::StringAlignmentNear, true);
        if (t.done) {
            float tw = wbTextWidth(g, t.text, 12, false);
            tw = std::min(tw, trc.Width);
            Gdiplus::Pen strike(p.sub, 1.0f);
            float ty = trc.Y + trc.Height / 2 + 1;
            g.DrawLine(&strike, trc.X, ty, trc.X + tw, ty);
        }

        // 删除
        Gdiplus::RectF del(WB_W - WB_PAD - 30, y + 7, 24, 24);
        if (hoverId == 2000 + (int)i) wbFillRound(g, del.X, del.Y, del.Width, del.Height, 6.0f, Gdiplus::Color(36, 0, 0, 0));
        if (hoverId == 2000 + (int)i || hot) {
            Gdiplus::Pen pen(Gdiplus::Color(150, 120, 120, 128), 1.4f);
            pen.SetStartCap(Gdiplus::LineCapRound);
            pen.SetEndCap(Gdiplus::LineCapRound);
            float cx = del.X + 12, cy = del.Y + 12;
            g.DrawLine(&pen, cx - 4, cy - 4, cx + 4, cy + 4);
            g.DrawLine(&pen, cx + 4, cy - 4, cx - 4, cy + 4);
        }
    }

    // 底部输入行
    float addY = WB_H - 52.0f;
    wbFillRound(g, WB_PAD, addY, WB_W - 2 * WB_PAD, 30.0f, 8.0f, p.card);
    wbStrokeRound(g, WB_PAD, addY, WB_W - 2 * WB_PAD, 30.0f, 8.0f, p.border, 1.0f);
    Gdiplus::RectF plus(WB_W - WB_PAD - 30, addY, 30, 30);
    bool plusHot = hoverId == 300;
    wbDrawText(g, L"＋", 15, true, plusHot ? p.accent : p.sub, plus, Gdiplus::StringAlignmentCenter);
}
void WbPanel::paintTimer(Gdiplus::Graphics& g) {
    const WbPalette& p = wbPalette(dark);
    const float cardW = WB_W - 2 * WB_PAD;

    // ===== 下班倒计时 =====
    Gdiplus::RectF offRc(WB_PAD, 92, cardW, 112);
    wbFillRound(g, offRc.X, offRc.Y, offRc.Width, offRc.Height, 12.0f, p.card);
    wbStrokeRound(g, offRc.X, offRc.Y, offRc.Width, offRc.Height, 12.0f, p.border, 1.0f);

    double nowSec = wbSecondsOfDay();
    double offSec = data.s.offworkMin * 60.0;
    double startSec = data.s.workStartMin * 60.0;
    bool overtime = data.s.offworkOn && nowSec >= offSec;
    double remain = offSec - nowSec;

    wbDrawText(g, overtime ? T(L"已下班", L"Off work") : T(L"下班倒计时", L"Until off work"),
               10, true, p.sub, Gdiplus::RectF(WB_PAD + 12, 100, 140, 16));

    std::wstring big;
    Gdiplus::Color bigColor = p.text;
    if (!data.s.offworkOn) {
        big = L"--:--";
        bigColor = p.sub;
    } else if (overtime) {
        big = L"+" + wbFmtClock(nowSec - offSec);
        bigColor = p.amber;
    } else {
        big = wbFmtClock(remain);
        bigColor = remain <= 15 * 60 ? p.red : (remain <= 3600 ? p.amber : p.text);
    }
    wbDrawText(g, big, 30, true, bigColor, Gdiplus::RectF(WB_PAD + 12, 112, 220, 40));

    std::wstring sub;
    if (!data.s.offworkOn) sub = T(L"倒计时已关闭", L"Countdown disabled");
    else if (overtime) sub = T(L"今天辛苦了 · 加班中 ", L"Overtime ") + wbFmtClock(nowSec - offSec) +
                             T(L" · 下班时间 ", L" · off at ") + wbFmtHM(data.s.offworkMin);
    else sub = wbFmtHM(data.s.offworkMin) + T(L" 下班 · 还剩 ", L" off · ") +
               wbFmt(L"%lld 分钟", (long long)(remain / 60 + 0.5)) + T(L"", L" left");
    wbDrawText(g, sub, 10, false, p.sub, Gdiplus::RectF(WB_PAD + 12, 154, cardW - 24, 16),
               Gdiplus::StringAlignmentNear, true);

    // 三色灯
    {
        float lx = offRc.X + offRc.Width - 24, ly = offRc.Y + 20;
        bool green = data.s.offworkOn && !overtime && remain > 3600;
        bool amber = data.s.offworkOn && !overtime && remain <= 3600 && remain > 900;
        bool red   = data.s.offworkOn && !overtime && remain <= 900;
        Gdiplus::Color dim(255, 236, 236, 241);
        if (dark) dim = Gdiplus::Color(255, 48, 48, 54);
        struct Lamp { bool on; Gdiplus::Color c; };
        Lamp lamps[3] = {
            { green, p.green },
            { amber, p.amber },
            { red || overtime, p.red }
        };
        for (int i = 0; i < 3; ++i) {
            float cy = ly + i * 15.0f;
            if (lamps[i].on) {
                double pulse = overtime ? (0.55 + 0.45 * std::sin(nowSec * 3.0)) : 1.0;
                int a = (int)wbClamp(40.0 + 90.0 * pulse, 0.0, 255.0);
                Gdiplus::SolidBrush glow(Gdiplus::Color(a, lamps[i].c.GetR(), lamps[i].c.GetG(), lamps[i].c.GetB()));
                g.FillEllipse(&glow, lx - 7.0f, cy - 7.0f, 20.0f, 20.0f);
                Gdiplus::SolidBrush b(lamps[i].c);
                g.FillEllipse(&b, lx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
            } else {
                Gdiplus::SolidBrush b(dim);
                g.FillEllipse(&b, lx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
            }
        }
        // − / ＋ 调下班时间（放在大时钟右侧，别压住下面的进度条）
        const wchar_t* adj[2] = { L"−", L"＋" };
        for (int i = 0; i < 2; ++i) {
            Gdiplus::RectF rc(WB_W - WB_PAD - 56 + i * 28, 150, 24, 18);
            bool hot = hoverId == 400 + i;
            wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 6.0f, hot ? p.cardHover : (dark ? Gdiplus::Color(255, 38, 38, 43) : Gdiplus::Color(255, 246, 246, 249)));
            wbDrawText(g, adj[i], 11, true, hot ? p.accent : p.sub, rc, Gdiplus::StringAlignmentCenter);
        }
    }

    // 进度条：上班 -> 下班
    {
        float ratio = 0.0f;
        if (data.s.offworkOn && offSec > startSec) {
            ratio = (float)((nowSec - startSec) / (offSec - startSec));
            ratio = wbClamp(ratio, 0.0f, 1.0f);
        }
        float barY = offRc.Y + offRc.Height - 14.0f, barW = offRc.Width - 24;
        wbFillRound(g, offRc.X + 12, barY, barW, 5.0f, 2.5f, p.track);
        if (ratio > 0) {
            Gdiplus::Color c = overtime ? p.amber : (remain <= 900 ? p.red : (remain <= 3600 ? p.amber : p.green));
            wbFillRound(g, offRc.X + 12, barY, std::max(5.0f, barW * ratio), 5.0f, 2.5f, c);
        }
    }

    // ===== 番茄钟 =====
    Gdiplus::RectF pomoRc(WB_PAD, 212, cardW, 240);
    wbFillRound(g, pomoRc.X, pomoRc.Y, pomoRc.Width, pomoRc.Height, 12.0f, p.card);
    wbStrokeRound(g, pomoRc.X, pomoRc.Y, pomoRc.Width, pomoRc.Height, 12.0f, p.border, 1.0f);

    wbDrawText(g, T(L"番茄钟", L"Pomodoro"), 10, true, p.sub,
               Gdiplus::RectF(pomoRc.X + 12, 220, 120, 16));

    // 齿轮
    {
        Gdiplus::RectF gr(pomoRc.X + pomoRc.Width - 34, 222, 22, 22);
        bool hot = hoverId == 142 || pomoGear;
        if (hot) wbFillRound(g, gr.X, gr.Y, gr.Width, gr.Height, 6.0f, dark ? Gdiplus::Color(255, 44, 44, 50) : Gdiplus::Color(255, 244, 244, 248));
        Gdiplus::Pen pen(hot ? p.accent : p.sub, 1.5f);
        float cx = gr.X + 11, cy = gr.Y + 11;
        g.DrawEllipse(&pen, cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
        for (int i = 0; i < 6; ++i) {
            double a = i * 3.14159265358979 / 3.0;
            g.DrawLine(&pen, cx + (float)std::cos(a) * 5.6f, cy + (float)std::sin(a) * 5.6f,
                             cx + (float)std::cos(a) * 7.6f, cy + (float)std::sin(a) * 7.6f);
        }
    }

    // 进度环
    int phaseTotalSec = pomoPhase == 1 ? data.s.pomoWork * 60
                       : pomoPhase == 2 ? data.s.pomoBreak * 60
                       : pomoPhase == 3 ? data.s.pomoLong * 60
                       : data.s.pomoWork * 60;
    double shown = pomoRunning || pomoRemain > 0
        ? pomoRemain
        : (pomoPhase == 2 ? data.s.pomoBreak * 60.0 : pomoPhase == 3 ? data.s.pomoLong * 60.0 : data.s.pomoWork * 60.0);
    float ratio = phaseTotalSec > 0 ? (float)(1.0 - shown / (double)phaseTotalSec) : 0.0f;
    ratio = wbClamp(ratio, 0.0f, 1.0f);

    Gdiplus::RectF ring(pomoRc.X + 14, 262, 104, 104);
    {
        Gdiplus::Pen track(p.track, 8.0f);
        g.DrawEllipse(&track, ring.X + 4, ring.Y + 4, ring.Width - 8, ring.Height - 8);
        Gdiplus::Color arcColor = pomoPhase == 1 ? p.accent : (pomoPhase == 0 ? p.sub : p.green);
        if (!pomoRunning && pomoRemain <= 0 && pomoPhase != 2 && pomoPhase != 3) arcColor = p.accent;
        Gdiplus::Pen arc(arcColor, 8.0f);
        arc.SetStartCap(Gdiplus::LineCapRound);
        arc.SetEndCap(Gdiplus::LineCapRound);
        if (ratio > 0.001f) {
            g.DrawArc(&arc, ring.X + 4, ring.Y + 4, ring.Width - 8, ring.Height - 8, -90.0f, 360.0f * ratio);
        }
    }
    {
        std::wstring phaseLabel = pomoPhase == 1 ? T(L"专注中", L"Focus")
                                : pomoPhase == 2 ? T(L"短休息", L"Break")
                                : pomoPhase == 3 ? T(L"长休息", L"Long break")
                                : T(L"准备好了", L"Ready");
        wbDrawText(g, phaseLabel, 10, false, p.sub,
                   Gdiplus::RectF(ring.X, ring.Y + 28, ring.Width, 16), Gdiplus::StringAlignmentCenter);
        wbDrawText(g, wbFmtClock(pomoRunning || pomoRemain > 0 ? shown : (double)phaseTotalSec), 22, true,
                   pomoRunning ? p.text : (pomoRemain > 0 ? p.text : p.sub),
                   Gdiplus::RectF(ring.X, ring.Y + 44, ring.Width, 30), Gdiplus::StringAlignmentCenter);
    }

    // 按钮
    {
        Gdiplus::RectF startRc(152, 292, 96, 34);
        bool running = pomoRunning;
        bool hot = hoverId == 140;
        wbFillRound(g, startRc.X, startRc.Y, startRc.Width, startRc.Height, 9.0f,
                    running ? (dark ? Gdiplus::Color(255, 52, 52, 58) : Gdiplus::Color(255, 243, 243, 246)) : p.accent);
        if (running) wbStrokeRound(g, startRc.X, startRc.Y, startRc.Width, startRc.Height, 9.0f, p.border, 1.0f);
        wbDrawText(g, running ? T(L"暂停", L"Pause") : T(L"开始专注", L"Start"),
                   12, true,
                   running ? p.text : Gdiplus::Color(255, 255, 255, 255), startRc, Gdiplus::StringAlignmentCenter);

        Gdiplus::RectF resetRc(152, 332, 96, 24);
        wbDrawText(g, T(L"重置", L"Reset"), 10, false,
                   hoverId == 141 ? p.text : p.sub, resetRc, Gdiplus::StringAlignmentCenter);
    }

    // 番茄计数
    {
        float x = 154, y = 366;
        for (int i = 0; i < data.s.pomoEvery; ++i) {
            bool filled = i < (pomoDone % data.s.pomoEvery) || (pomoDone > 0 && pomoDone % data.s.pomoEvery == 0 && i < data.s.pomoEvery);
            if (pomoDone == 0) filled = false;
            wbDrawTomato(g, x + i * 18.0f, y, 6.0f,
                         filled ? p.red : (dark ? Gdiplus::Color(255, 62, 62, 68) : Gdiplus::Color(255, 238, 238, 242)),
                         filled ? p.green : (dark ? Gdiplus::Color(255, 48, 48, 54) : Gdiplus::Color(255, 226, 226, 232)));
        }
        wbDrawText(g, wbFmt(L"×%d", data.s.pomoEvery), 9, false, p.sub,
                   Gdiplus::RectF(154 + data.s.pomoEvery * 18.0f, 358, 40, 16));
    }

    // 时长设置
    if (pomoGear) {
        struct Row { const wchar_t* zh; const wchar_t* en; int val; int idM; int idP; };
        Row rows[4] = {
            { L"专注", L"Focus", data.s.pomoWork, 150, 151 },
            { L"休息", L"Break", data.s.pomoBreak, 152, 153 },
            { L"长休", L"Long", data.s.pomoLong, 154, 155 },
            { L"轮数", L"Rounds", data.s.pomoEvery, 156, 157 }
        };
        for (int i = 0; i < 4; ++i) {
            float rx = (i % 2 == 0) ? 152 : 236;
            float ry = (i < 2) ? 372 : 402;
            wbDrawText(g, en() ? rows[i].en : rows[i].zh, 10, false, p.sub,
                       Gdiplus::RectF(rx, ry - 4, 44, 16));
            std::wstring val = wbFmt(L"%d", rows[i].val);
            wbDrawText(g, val, 10, true, p.text, Gdiplus::RectF(rx + 44, ry - 4, 20, 16),
                       Gdiplus::StringAlignmentCenter);
            for (int s = 0; s < 2; ++s) {
                Gdiplus::RectF br(rx + 24 + s * 30, ry, 18, 18);
                bool hot = hoverId == (s == 0 ? rows[i].idM : rows[i].idP);
                wbFillRound(g, br.X, br.Y, br.Width, br.Height, 5.0f,
                            hot ? p.cardHover : (dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 246, 246, 249)));
                wbDrawText(g, s == 0 ? L"−" : L"＋", 10, true, hot ? p.accent : p.sub, br, Gdiplus::StringAlignmentCenter);
            }
        }
    }

    // ===== 起身提醒 =====
    Gdiplus::RectF remindRc(WB_PAD, 460, cardW, 86);
    wbFillRound(g, remindRc.X, remindRc.Y, remindRc.Width, remindRc.Height, 12.0f, p.card);
    wbStrokeRound(g, remindRc.X, remindRc.Y, remindRc.Width, remindRc.Height, 12.0f, p.border, 1.0f);
    wbDrawText(g, T(L"起身提醒", L"Stretch reminder"), 10, true, p.text,
               Gdiplus::RectF(remindRc.X + 12, 468, 140, 18));
    {
        // 开关
        Gdiplus::RectF sw(remindRc.X + remindRc.Width - 46, 464, 40, 22);
        bool on = data.s.remindOn;
        wbFillRound(g, sw.X, sw.Y, sw.Width, sw.Height, 11.0f, on ? p.green : p.track);
        float knobX = on ? sw.X + sw.Width - 18 : sw.X + 4;
        wbFillRound(g, knobX, sw.Y + 3, 16, 16, 8.0f, Gdiplus::Color(255, 255, 255, 255));
    }
    std::wstring line2 = data.s.remindOn
        ? wbFmt(T(L"每 %d 分钟提醒走动 / 喝水 / 伸懒腰", L"Every %d min: move, water, stretch").c_str(), data.s.remindMin)
        : T(L"已关闭，专注时不会打扰你", L"Off — no interruptions while you focus");
    wbDrawText(g, line2, 10, false, p.sub,
               Gdiplus::RectF(remindRc.X + 12, 486, remindRc.Width - 24, 16), Gdiplus::StringAlignmentNear, true);

    if (data.s.remindOn) {
        double left = nextRemind - nowSeconds();
        if (left < 0) left = 0;
        std::wstring line3 = T(L"下次 ", L"Next in ") + wbFmtClock(left);
        wbDrawText(g, line3, 10, true, p.text, Gdiplus::RectF(remindRc.X + 12, 508, 120, 18));
        // 马上提醒
        Gdiplus::RectF nowRc(remindRc.X + remindRc.Width - 116, 504, 40, 20);
        bool hot = hoverId == 163;
        wbFillRound(g, nowRc.X, nowRc.Y, nowRc.Width, nowRc.Height, 6.0f, hot ? p.accentSoft : (dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 246, 246, 249)));
        wbDrawText(g, T(L"现在", L"Now"), 10, true, hot ? p.accent : p.sub, nowRc, Gdiplus::StringAlignmentCenter);
        // 间隔 − / ＋
        for (int i = 0; i < 2; ++i) {
            Gdiplus::RectF rc(remindRc.X + remindRc.Width - 72 + i * 24, 504, 20, 20);
            bool hot2 = hoverId == 161 + i;
            wbFillRound(g, rc.X, rc.Y, rc.Width, rc.Height, 6.0f, hot2 ? p.cardHover : (dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 246, 246, 249)));
            wbDrawText(g, i == 0 ? L"−" : L"＋", 10, true, hot2 ? p.accent : p.sub, rc, Gdiplus::StringAlignmentCenter);
        }
    }
}

void WbPanel::paint() {
    if (!hwnd) return;
    PAINTSTRUCT ps = {};
    HDC hdc = BeginPaint(hwnd, &ps);
    if (!hdc) return;
    RECT cr = {};
    GetClientRect(hwnd, &cr);
    int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
    if (cw <= 0 || ch <= 0) { EndPaint(hwnd, &ps); return; }

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, cw, ch);
    HBITMAP old = (HBITMAP)SelectObject(memDC, bmp);
    {
        Gdiplus::Graphics g(memDC);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.ScaleTransform(k, k);

        const WbPalette& p = wbPalette(dark);
        Gdiplus::SolidBrush bg(p.bg);
        g.FillRectangle(&bg, 0.0f, 0.0f, WB_W + 2.0f, WB_H + 2.0f);
        wbStrokeRound(g, 0.5f, 0.5f, WB_W - 1, WB_H - 1, 14.0f,
                      dark ? Gdiplus::Color(255, 58, 58, 66) : Gdiplus::Color(255, 214, 214, 222), 1.0f);

        paintHeader(g);
        if (data.s.tab == 0) paintNotes(g);
        else if (data.s.tab == 1) paintPlan(g);
        else paintTimer(g);
    }
    BitBlt(hdc, 0, 0, cw, ch, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, old);
    DeleteObject(bmp);
    DeleteDC(memDC);
    EndPaint(hwnd, &ps);
}

// -----------------------------------------------------------------------------
// 猫咪提醒气泡（分层窗口，猫咪头顶弹出，几秒后淡出）
// -----------------------------------------------------------------------------
inline bool wbIsDarkMode();

struct WbBubble {
    HWND hwnd = nullptr;
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HBITMAP oldBmp = nullptr;
    void* bits = nullptr;
    int w = 0, h = 0;
    float k = 1.0f;
    bool dark = false;
    std::wstring title, body;
    double startAt = 0.0;
    double until = 0.0;
    bool onScreen = false;
};
static WbBubble g_bubble;

inline void wbBubbleDestroy() {
    if (g_bubble.hwnd && IsWindow(g_bubble.hwnd)) DestroyWindow(g_bubble.hwnd);
    g_bubble.hwnd = nullptr;
    if (g_bubble.dc) {
        if (g_bubble.oldBmp) SelectObject(g_bubble.dc, g_bubble.oldBmp);
        if (g_bubble.bmp) DeleteObject(g_bubble.bmp);
        DeleteDC(g_bubble.dc);
    }
    g_bubble = WbBubble();
}

inline void wbBubbleHide() {
    if (g_bubble.hwnd && g_bubble.onScreen) {
        ShowWindow(g_bubble.hwnd, SW_HIDE);
    }
    g_bubble.onScreen = false;
    g_bubble.until = 0.0;
}

// 把 GDI+ 画出来的直通 alpha 转成预乘 alpha（UpdateLayeredWindow 要求）
inline void wbPremultiply32(void* bits, int w, int h) {
    uint8_t* p = (uint8_t*)bits;
    size_t count = (size_t)w * (size_t)h;
    for (size_t i = 0; i < count; ++i) {
        uint8_t b = p[0], g = p[1], r = p[2], a = p[3];
        if (a == 255) { p += 4; continue; }
        if (a == 0) { p[0] = p[1] = p[2] = 0; p += 4; continue; }
        p[0] = (uint8_t)((b * a + 127) / 255);
        p[1] = (uint8_t)((g * a + 127) / 255);
        p[2] = (uint8_t)((r * a + 127) / 255);
        p += 4;
    }
}

inline void wbBubbleShow(AppState* app, const std::wstring& title, const std::wstring& body, double seconds = 7.0);

inline void wbBubblePaint() {
    if (!g_bubble.dc) return;
    int w = g_bubble.w, h = g_bubble.h;
    float k = g_bubble.k;
    {
        Gdiplus::Graphics g(g_bubble.dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        g.ScaleTransform(k, k);
        const WbPalette& p = wbPalette(g_bubble.dark);
        float bw = (float)w / k - 2.0f, bh = (float)h / k - 10.0f;
        // 尾巴
        Gdiplus::GraphicsPath tail;
        float tailY = bh - 1.0f;
        tail.AddLine(bw * 0.5f - 9.0f, tailY, bw * 0.5f, tailY + 9.0f);
        tail.AddLine(bw * 0.5f, tailY + 9.0f, bw * 0.5f + 9.0f, tailY);
        tail.CloseFigure();
        Gdiplus::SolidBrush tailBrush(g_bubble.dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 255, 255, 255));
        g.FillPath(&tailBrush, &tail);
        // 卡片
        wbFillRound(g, 1.0f, 1.0f, bw, bh, 12.0f,
                    g_bubble.dark ? Gdiplus::Color(255, 40, 40, 46) : Gdiplus::Color(255, 255, 255, 255));
        wbStrokeRound(g, 1.0f, 1.0f, bw, bh, 12.0f, p.border, 1.0f);
        // 左侧强调块
        wbFillRound(g, 8.0f, 14.0f, 3.5f, bh - 28.0f, 2.0f, p.accent);
        wbDrawText(g, g_bubble.title, 12, true, p.text,
                   Gdiplus::RectF(20, 10, bw - 32, 20), Gdiplus::StringAlignmentNear, true);
        wbDrawText(g, g_bubble.body, 10.5f == 0 ? 11 : 11, false, p.sub,
                   Gdiplus::RectF(20, 30, bw - 32, bh - 42), Gdiplus::StringAlignmentNear, false, true);
    }
    wbPremultiply32(g_bubble.bits, w, h);
}

inline void wbBubbleCreate() {
    if (g_bubble.hwnd) return;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    static bool registered = false;
    const wchar_t* cls = L"KuroCatBubbleClass";
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = inst;
        wc.lpszClassName = cls;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassExW(&wc) != 0;
    }
    HDC wbScreen = GetDC(nullptr);
    g_bubble.k = wbClamp((float)GetDeviceCaps(wbScreen, LOGPIXELSY) / 96.0f, 0.8f, 2.0f);
    ReleaseDC(nullptr, wbScreen);
    g_bubble.w = (int)std::lround(316.0f * g_bubble.k);
    g_bubble.h = (int)std::lround(96.0f * g_bubble.k);
    g_bubble.dark = wbIsDarkMode();

    HDC screen = GetDC(nullptr);
    g_bubble.dc = CreateCompatibleDC(screen);
    ReleaseDC(nullptr, screen);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = g_bubble.w;
    bi.bmiHeader.biHeight = -g_bubble.h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g_bubble.bmp = CreateDIBSection(g_bubble.dc, &bi, DIB_RGB_COLORS, &g_bubble.bits, nullptr, 0);
    if (g_bubble.bmp) g_bubble.oldBmp = (HBITMAP)SelectObject(g_bubble.dc, g_bubble.bmp);

    g_bubble.hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_TOPMOST,
        cls, L"KuroCatBubble", WS_POPUP, 0, 0, g_bubble.w, g_bubble.h, nullptr, nullptr, inst, nullptr);
}

inline void wbBubbleShow(AppState* app, const std::wstring& title, const std::wstring& body, double seconds) {
    if (!app || !app->hwnd) return;
    wbBubbleCreate();
    if (!g_bubble.hwnd) return;
    g_bubble.title = title;
    g_bubble.body = body;
    g_bubble.dark = wbIsDarkMode();
    wbBubblePaint();
    g_bubble.startAt = nowSeconds();
    g_bubble.until = g_bubble.startAt + seconds;

    // 放在猫咪头顶
    RECT cat = {};
    GetWindowRect(app->hwnd, &cat);
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = cat.left + (cat.right - cat.left) / 2 - g_bubble.w / 2;
    int y = cat.top - g_bubble.h + (int)std::lround(52.0f * g_bubble.k);
    int minY = work.top + (int)(8 * g_bubble.k);
    if (y < minY) y = cat.bottom - (int)(40 * g_bubble.k);
    x = (int)wbClamp((float)x, (float)work.left + 4, (float)(work.right - g_bubble.w - 4));
    y = (int)wbClamp((float)y, (float)minY, (float)(work.bottom - g_bubble.h - 4));

    HDC screen = GetDC(nullptr);
    POINT dst = { x, y };
    SIZE size = { g_bubble.w, g_bubble.h };
    POINT src = { 0, 0 };
    BLENDFUNCTION blend = {};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(g_bubble.hwnd, screen, &dst, &size, g_bubble.dc, &src, 0, &blend, ULW_ALPHA);
    ReleaseDC(nullptr, screen);
    ShowWindow(g_bubble.hwnd, SW_SHOWNOACTIVATE);
    g_bubble.onScreen = true;
}

inline void wbBubbleTick(double now) {
    if (!g_bubble.hwnd || !g_bubble.onScreen) return;
    if (now >= g_bubble.until) { wbBubbleHide(); return; }
    double left = g_bubble.until - now;
    double age = now - g_bubble.startAt;
    float alpha = 1.0f;
    if (age < 0.22) alpha = (float)(age / 0.22);
    else if (left < 0.6) alpha = (float)(left / 0.6f);
    alpha = wbClamp(alpha, 0.0f, 1.0f);
    HDC screen = GetDC(nullptr);
    POINT dst = { 0, 0 };
    RECT wr = {};
    GetWindowRect(g_bubble.hwnd, &wr);
    dst.x = wr.left;
    dst.y = wr.top;
    SIZE size = { g_bubble.w, g_bubble.h };
    POINT src = { 0, 0 };
    BLENDFUNCTION blend = {};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = (BYTE)std::lround(alpha * 255.0f);
    blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(g_bubble.hwnd, screen, &dst, &size, g_bubble.dc, &src, 0, &blend, ULW_ALPHA);
    ReleaseDC(nullptr, screen);
}

// -----------------------------------------------------------------------------
// 面板窗口过程
// -----------------------------------------------------------------------------
inline LRESULT CALLBACK wbEditSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WbPanel* wb = g_wb;
    if (msg == WM_KEYDOWN && wb) {
        if (wp == VK_RETURN && hwnd == wb->taskEdit) {
            wb->submitTask();
            return 0;
        }
        if (wp == VK_ESCAPE) {
            wb->close();
            return 0;
        }
    }
    return CallWindowProcW(g_wbPrevEditProc, hwnd, msg, wp, lp);
}

inline LRESULT CALLBACK wbPanelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WbPanel* wb = g_wb;
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            if (wb) wb->paint();
            return 0;
        case WM_TIMER:
            if (wb && wp == 1) wb->tick();
            return 0;
        case WM_MOUSEMOVE: {
            if (!wb) break;
            float x = (float)(short)LOWORD(lp) / wb->k;
            float y = (float)(short)HIWORD(lp) / wb->k;
            int id = wb->hitTest(x, y);
            if (id != wb->hoverId) {
                wb->hoverId = id;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!wb->trackingLeave) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                wb->trackingLeave = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            if (wb) {
                wb->trackingLeave = false;
                wb->hoverId = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            if (!wb) return 0;
            SetFocus(hwnd);
            float x = (float)(short)LOWORD(lp) / wb->k;
            float y = (float)(short)HIWORD(lp) / wb->k;
            int id = wb->hitTest(x, y);
            if (id == WB_HIT_DRAG) {
                wb->data.s.follow = false;
                wb->markDirty();
                ReleaseCapture();
                SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
                return 0;
            }
            if (id) wb->onClick(Gdiplus::RectF(x, y, 1, 1), id);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (!wb) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            float step = -(float)delta / 120.0f * 40.0f;
            if (wb->data.s.tab == 0) {
                wb->scrollNotes = wbClamp(wb->scrollNotes + step, 0.0f, wb->maxScrollNotes);
            } else if (wb->data.s.tab == 1) {
                wb->scrollTasks = wbClamp(wb->scrollTasks + step, 0.0f, wb->maxScrollTasks);
            }
            wb->placeEdits();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wp;
            HWND ctl = (HWND)lp;
            if (!wb) break;
            int id = GetDlgCtrlID(ctl);
            const WbPalette& p = wbPalette(wb->dark);
            SetBkMode(hdc, OPAQUE);
            if (id >= 900 && id < 999) {
                int idx = id - 900;
                int color = (idx >= 0 && idx < (int)wb->data.notes.size()) ? wbClamp(wb->data.notes[idx].color, 0, 4) : 0;
                SetTextColor(hdc, RGB(p.noteInk[color].GetR(), p.noteInk[color].GetG(), p.noteInk[color].GetB()));
                SetBkColor(hdc, RGB(p.notes[color].GetR(), p.notes[color].GetG(), p.notes[color].GetB()));
                return (LRESULT)wbBrushForColor(color, wb->dark);
            }
            SetTextColor(hdc, RGB(p.text.GetR(), p.text.GetG(), p.text.GetB()));
            SetBkColor(hdc, RGB(p.card.GetR(), p.card.GetG(), p.card.GetB()));
            return (LRESULT)wbCardBrush(wb->dark);
        }
        case WM_COMMAND: {
            if (!wb) break;
            int id = LOWORD(wp);
            if (HIWORD(wp) == EN_CHANGE) {
                HWND ctl = (HWND)lp;
                int idx = id - 900;
                if (idx >= 0 && idx < (int)wb->data.notes.size() && ctl == wb->noteEdits[idx] && !wb->syncing) {
                    int len = GetWindowTextLengthW(ctl);
                    std::wstring txt;
                    if (len > 0) {
                        std::vector<wchar_t> buf((size_t)len + 1, 0);
                        GetWindowTextW(ctl, buf.data(), len + 1);
                        txt.assign(buf.data(), (size_t)len);
                    }
                    if (wb->data.notes[idx].text != txt) {
                        wb->data.notes[idx].text = txt;
                        wb->markDirty();
                    }
                }
            }
            return 0;
        }
        case WM_CLOSE:
            if (wb) wb->close();
            return 0;
        case WM_EXITSIZEMOVE:
            if (wb && !wb->data.s.follow) {
                RECT rc = {};
                GetWindowRect(hwnd, &rc);
                wb->data.s.panelX = rc.left;
                wb->data.s.panelY = rc.top;
                wb->markDirty();
            }
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            if (wb) {
                wb->flushSave(true);
                wb->hwnd = nullptr;
                if (wb->editFont) { DeleteObject(wb->editFont); wb->editFont = nullptr; }
                wb->noteEdits.clear();
                wb->taskEdit = nullptr;
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// -----------------------------------------------------------------------------
// 面板逻辑
// -----------------------------------------------------------------------------
int WbPanel::hitTest(float x, float y) const {
    for (const WbHit& h : hits) {
        if (x >= h.rc.X && x <= h.rc.X + h.rc.Width && y >= h.rc.Y && y <= h.rc.Y + h.rc.Height) {
            // 头部按钮优先于拖拽区（hits 里拖拽区在最后，先命中按钮）
            if (h.id == WB_HIT_DRAG) continue;
            return h.id;
        }
    }
    for (const WbHit& h : hits) {
        if (h.id == WB_HIT_DRAG && x >= h.rc.X && x <= h.rc.X + h.rc.Width && y >= h.rc.Y && y <= h.rc.Y + h.rc.Height)
            return WB_HIT_DRAG;
    }
    return 0;
}

void WbPanel::markDirty() {
    data.dirty = true;
    data.dirtyAt = nowSeconds();
    saveDue = data.dirtyAt + 1.0;
}

void WbPanel::flushSave(bool force) {
    if (!data.dirty) return;
    double now = nowSeconds();
    if (!force && now < saveDue) return;
    wbSaveData(data);
    data.dirty = false;
}

void WbPanel::open(int tab) {
    if (!app) return;
    if (tab >= 0 && tab <= 2) data.s.tab = tab;
    if (!hwnd) {
        HINSTANCE inst = GetModuleHandleW(nullptr);
        static bool registered = false;
        const wchar_t* cls = L"KuroCatWorkbenchClass";
        if (!registered) {
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = wbPanelProc;
            wc.hInstance = inst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.hbrBackground = nullptr;
            wc.lpszClassName = cls;
            registered = RegisterClassExW(&wc) != 0;
        }
        if (!registered) return;

        k = wbClamp((float)GetDeviceCaps(GetDC(nullptr), LOGPIXELSY) / 96.0f, 0.8f, 2.2f);
        ReleaseDC(nullptr, GetDC(nullptr));
        // 屏幕装不下就整体缩小（小屏笔记本 + 150% 缩放）
        RECT work = {};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        float fitW = (float)(work.right - work.left) / WB_W;
        float fitH = (float)(work.bottom - work.top) / WB_H;
        k = std::min(k, std::min(fitW, fitH));
        k = wbClamp(k, 0.62f, 2.2f);

        int w = (int)std::lround(WB_W * k), h = (int)std::lround(WB_H * k);
        int x = work.left + (work.right - work.left - w) / 2;
        int y = work.top + (work.bottom - work.top - h) / 2;
        hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, cls, L"KuroCat Workbench",
                               WS_POPUP | WS_CLIPCHILDREN, x, y, w, h,
                               nullptr, nullptr, inst, nullptr);
        if (!hwnd) return;
        dark = wbIsDarkMode();
        // 圆角（Win11 上允许 DWM 自己再修圆一次）
        HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, (int)std::lround(28.0f * k), (int)std::lround(28.0f * k));
        if (rgn) SetWindowRgn(hwnd, rgn, FALSE);
        ensureEdits();
        SetTimer(hwnd, 1, 100, nullptr);
        lastTick = nowSeconds();
        // 提醒计时从打开面板开始算
        if (nextRemind <= 0) nextRemind = nowSeconds() + data.s.remindMin * 60.0;
    }
    userClosed = false;
    ShowWindow(hwnd, SW_SHOW);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    layoutFollowPosition();
    computeLayout();
    placeEdits();
    InvalidateRect(hwnd, nullptr, FALSE);
    syncEditTexts();
    markDirty();
}

void WbPanel::showTab(int t) {
    data.s.tab = wbClamp(t, 0, 2);
    hoverId = 0;
    markDirty();
    if (hwnd) {
        computeLayout();
        placeEdits();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void WbPanel::close() {
    if (!hwnd) return;
    userClosed = true;
    flushSave(true);
    ShowWindow(hwnd, SW_HIDE);
}

void WbPanel::addNote() {
    WbNote n;
    n.text = L"";
    n.color = (int)(data.notes.size() % 5);
    data.notes.push_back(n);
    markDirty();
    ensureEdits();
    scrollNotes = std::max(0.0f, 118.0f + (float)data.notes.size() * 92.0f - (WB_H - 40.0f));
    computeLayout();
    placeEdits();
    syncEditTexts();
    InvalidateRect(hwnd, nullptr, FALSE);
    if (!noteEdits.empty()) {
        HWND last = noteEdits.back();
        ShowWindow(last, SW_SHOW);
        SetFocus(last);
    }
}

// -----------------------------------------------------------------------------
// 计划表：一周视图
// -----------------------------------------------------------------------------
std::wstring WbPanel::viewWeekStart() const {
    // 始终以「今天所在的周」为基准再偏移，避免和选中日所在周叠加
    return wbDateAddDays(wbWeekStartOf(wbTodayString()), planWeekOffset * 7);
}

std::wstring& WbPanel::selectedDay() {
    if (data.planSelected.size() != 10) {
        data.planSelected = (data.planToday.size() == 10) ? data.planToday : wbTodayString();
    }
    return data.planSelected;
}

std::vector<WbTask>& WbPanel::selectedTasks() {
    return data.plans[selectedDay()];
}

void WbPanel::updateTaskCue() {
    if (!taskEdit) return;
    const std::wstring day = selectedDay();
    std::wstring cue = en()
        ? (L"Add to " + wbMonthDayText(day, true) + L", press Enter")
        : (L"添加到 " + wbMonthDayText(day, false) + L"，回车确认");
    SendMessageW(taskEdit, 0x1501 /* EM_SETCUEBANNER */, FALSE, (LPARAM)cue.c_str());
}

void WbPanel::selectDay(const std::wstring& day) {
    if (day.size() != 10) return;
    data.planSelected = day;
    planWeekOffset = wbDaysBetween(wbWeekStartOf(wbTodayString()), wbWeekStartOf(day)) / 7;
    scrollTasks = 0.0f;
    markDirty();
    updateTaskCue();
    if (hwnd) {
        computeLayout();
        placeEdits();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void WbPanel::shiftWeek(int weeks) {
    planWeekOffset += weeks;
    const std::wstring start = viewWeekStart();
    const std::wstring end = wbDateAddDays(start, 6);
    const std::wstring today = wbTodayString();
    if (data.planSelected < start || data.planSelected > end) {
        data.planSelected = (today >= start && today <= end) ? today : start;
    }
    scrollTasks = 0.0f;
    markDirty();
    updateTaskCue();
    if (hwnd) {
        computeLayout();
        placeEdits();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

void WbPanel::submitTask() {
    if (!taskEdit) return;
    int len = GetWindowTextLengthW(taskEdit);
    if (len <= 0) return;
    std::vector<wchar_t> buf((size_t)len + 1, 0);
    GetWindowTextW(taskEdit, buf.data(), len + 1);
    std::wstring txt(buf.data(), (size_t)len);
    // 去掉首尾空白
    size_t b = txt.find_first_not_of(L" \t\r\n");
    size_t e = txt.find_last_not_of(L" \t\r\n");
    if (b == std::wstring::npos) { SetWindowTextW(taskEdit, L""); return; }
    txt = txt.substr(b, e - b + 1);
    WbTask t;
    t.text = txt;
    selectedTasks().push_back(t);
    SetWindowTextW(taskEdit, L"");
    markDirty();
    scrollTasks = std::max(0.0f, 196.0f + (float)selectedTasks().size() * 38.0f - (WB_H - 120.0f));
    computeLayout();
    placeEdits();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void WbPanel::startPausePomodoro() {
    if (pomoRunning) {
        pomoRunning = false;
        markDirty();
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (pomoRemain <= 0.0) {
        pomoPhase = 1;
        pomoRemain = data.s.pomoWork * 60.0;
    }
    pomoRunning = true;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void WbPanel::resetPomodoro() {
    pomoRunning = false;
    pomoPhase = 0;
    pomoRemain = 0.0;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void WbPanel::advancePomodoroPhase() {
    // 专注结束 -> 自动进入休息；休息结束 -> 回到待开始，等你点下一次
    if (pomoPhase == 1) {
        ++pomoDone;
        bool longBreak = data.s.pomoEvery > 0 && (pomoDone % data.s.pomoEvery == 0);
        pomoPhase = longBreak ? 3 : 2;
        pomoRemain = (longBreak ? data.s.pomoLong : data.s.pomoBreak) * 60.0;
        pomoRunning = true;
        MessageBeep(MB_ICONASTERISK);
        wbBubbleShow(app,
            longBreak ? T(L"🍅 一组番茄完成", L"🍅 A set of pomodoros done")
                      : T(L"🍅 专注结束，休息一下", L"🍅 Focus done — take a break"),
            longBreak ? T(L"起来走动一下，喝点水，再回来战下一组～", L"Walk around, grab water, then come back.")
                      : wbFmt(T(L"休息 %d 分钟，看看远处让眼睛放松。", L"Rest for %d min and look far away.").c_str(), data.s.pomoBreak),
            longBreak ? 8.0 : 6.0);
        nudgeCat(2);
    } else {
        pomoPhase = 0;
        pomoRemain = 0.0;
        pomoRunning = false;
        MessageBeep(MB_ICONASTERISK);
        wbBubbleShow(app, T(L"⏰ 休息结束", L"⏰ Break over"),
                     T(L"准备下一个番茄吧，猫猫帮你计时～", L"Ready for the next pomodoro?"), 5.0);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

void WbPanel::fireReminder() {
    static const wchar_t* zh[] = {
        L"起来走两步吧，坐太久腰会抗议的～",
        L"喝口水，顺便伸个懒腰，肩膀放松一下。",
        L"看看六米外的地方 20 秒，眼睛也需要喘口气。",
        L"站起来活动 1 分钟，猫猫陪你一起伸懒腰。"
    };
    static const wchar_t* enTexts[] = {
        L"Stand up and stretch — your back will thank you.",
        L"Drink some water and roll your shoulders.",
        L"Look 6 m away for 20 seconds and rest your eyes.",
        L"One minute of movement, the cat stretches with you."
    };
    int i = remindIdx % 4;
    ++remindIdx;
    MessageBeep(MB_ICONASTERISK);
    wbBubbleShow(app, T(L"该起来动一动啦", L"Time to move"),
                 en() ? std::wstring(enTexts[i]) : std::wstring(zh[i]), 7.0);
    nudgeCat(1);
    nextRemind = nowSeconds() + data.s.remindMin * 60.0;
    InvalidateRect(hwnd, nullptr, FALSE);
}

void WbPanel::nudgeCat(int strength) {
    if (!app || !app->hwnd) return;
    AppState& a = *app;
    a.physics.sleepiness = 0.0f;
    a.physics.petHeadIntensity = std::max(a.physics.petHeadIntensity, 0.85f);
    a.physics.petBodyIntensity = std::max(a.physics.petBodyIntensity, 0.5f);
    a.physics.headTilt.velocity += 18.0f + 8.0f * (float)strength;
    int count = strength >= 2 ? 8 : 5;
    for (int i = 0; i < count; ++i) {
        PurrSparkle sp;
        sp.position = Pt{ CatPhysics::SeatAnchor.x + (float)(i - count / 2) * 20.0f,
                          CatPhysics::SeatAnchor.y - 128.0f };
        sp.velocity = Pt{ (float)((i % 2) ? 1 : -1) * (7.0f + (float)i * 2.0f), -20.0f - (float)i * 3.0f };
        sp.age = 0.0f;
        sp.lifetime = 1.2f;
        sp.isSleepZ = false;
        a.physics.sparkles.push_back(sp);
    }
    a.forceRedraw = true;
    a.nextFrameTime = std::min(a.nextFrameTime, nowSeconds());
}

void WbPanel::onClick(const Gdiplus::RectF&, int id) {
    switch (id) {
        case 10: case 11: case 12:
            showTab(id - 10);
            return;
        case 170: {
            data.s.follow = !data.s.follow;
            if (data.s.follow) {
                layoutFollowPosition();
            } else {
                RECT rc = {};
                GetWindowRect(hwnd, &rc);
                data.s.panelX = rc.left;
                data.s.panelY = rc.top;
            }
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
        case 171:
            close();
            return;
        case 30:
            addNote();
            return;
        case 300:
            submitTask();
            return;
        case 400:
            data.s.offworkMin = ((data.s.offworkMin - 15) % 1440 + 1440) % 1440;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 401:
            data.s.offworkMin = (data.s.offworkMin + 15) % 1440;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 140:
            startPausePomodoro();
            return;
        case 141:
            resetPomodoro();
            return;
        case 142:
            pomoGear = !pomoGear;
            computeLayout();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 150: data.s.pomoWork = wbClamp(data.s.pomoWork - 5, 5, 120); goto pomoDirty;
        case 151: data.s.pomoWork = wbClamp(data.s.pomoWork + 5, 5, 120); goto pomoDirty;
        case 152: data.s.pomoBreak = wbClamp(data.s.pomoBreak - 1, 1, 60); goto pomoDirty;
        case 153: data.s.pomoBreak = wbClamp(data.s.pomoBreak + 1, 1, 60); goto pomoDirty;
        case 154: data.s.pomoLong = wbClamp(data.s.pomoLong - 5, 5, 90); goto pomoDirty;
        case 155: data.s.pomoLong = wbClamp(data.s.pomoLong + 5, 5, 90); goto pomoDirty;
        case 156: data.s.pomoEvery = wbClamp(data.s.pomoEvery - 1, 2, 8); goto pomoDirty;
        case 157: data.s.pomoEvery = wbClamp(data.s.pomoEvery + 1, 2, 8); goto pomoDirty;
        pomoDirty:
            if (!pomoRunning && pomoRemain <= 0) pomoPhase = 0;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 160:
            data.s.remindOn = !data.s.remindOn;
            if (data.s.remindOn) nextRemind = nowSeconds() + data.s.remindMin * 60.0;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 161:
            data.s.remindMin = wbClamp(data.s.remindMin - 5, 5, 240);
            nextRemind = nowSeconds() + data.s.remindMin * 60.0;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 162:
            data.s.remindMin = wbClamp(data.s.remindMin + 5, 5, 240);
            nextRemind = nowSeconds() + data.s.remindMin * 60.0;
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        case 163:
            fireReminder();
            return;
        default:
            break;
    }
    // 一周视图：点某天、翻周、回到今天
    if (id >= 500 && id <= 506) {
        selectDay(wbDateAddDays(viewWeekStart(), id - 500));
        return;
    }
    if (id == 510) { shiftWeek(-1); return; }
    if (id == 511) { shiftWeek(1); return; }
    if (id == 512) {
        planWeekOffset = 0;
        selectDay(wbTodayString());
        return;
    }
    if (id >= 40 && id < 500) {
        int idx = id - 40;
        if (idx >= 0 && idx < (int)data.notes.size()) {
            data.notes.erase(data.notes.begin() + idx);
            if (scrollNotes > maxScrollNotes) scrollNotes = maxScrollNotes;
            markDirty();
            ensureEdits();
            computeLayout();
            placeEdits();
            syncEditTexts();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return;
    }
    if (id >= 1000 && id < 2000) {
        int idx = id - 1000;
        std::vector<WbTask>& tasks = selectedTasks();
        if (idx >= 0 && idx < (int)tasks.size()) {
            tasks[idx].done = !tasks[idx].done;
            if (tasks[idx].done) MessageBeep(MB_OK);
            markDirty();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return;
    }
    if (id >= 2000 && id < 3000) {
        int idx = id - 2000;
        std::vector<WbTask>& tasks = selectedTasks();
        if (idx >= 0 && idx < (int)tasks.size()) {
            tasks.erase(tasks.begin() + idx);
            markDirty();
            computeLayout();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return;
    }
}

void WbPanel::layoutFollowPosition() {
    if (!hwnd || !app || !app->hwnd) return;
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = (int)std::lround(WB_W * k), h = (int)std::lround(WB_H * k);
    int gap = (int)std::lround(10.0f * k);
    int x, y;
    if (data.s.follow) {
        RECT cat = {};
        GetWindowRect(app->hwnd, &cat);
        x = cat.right + gap;
        if (x + w > work.right - (int)(6 * k)) x = cat.left - gap - w;
        if (x < work.left + (int)(6 * k)) x = work.right - w - (int)(6 * k);
        y = cat.top + ((cat.bottom - cat.top) - h) / 2;
    } else {
        x = data.s.panelX;
        y = data.s.panelY;
        if (x <= -90000 || y <= -90000) {
            RECT cat = {};
            GetWindowRect(app->hwnd, &cat);
            x = cat.left - w - gap;
            y = cat.top + ((cat.bottom - cat.top) - h) / 2;
        }
    }
    int minX = work.left + (int)(6 * k), minY = work.top + (int)(6 * k);
    int maxX = std::max(minX, (int)work.right - w - (int)(6 * k));
    int maxY = std::max(minY, (int)work.bottom - h - (int)(6 * k));
    x = (int)wbClamp((float)x, (float)minX, (float)maxX);
    y = (int)wbClamp((float)y, (float)minY, (float)maxY);
    RECT cur = {};
    GetWindowRect(hwnd, &cur);
    if (std::abs(cur.left - x) > 1 || std::abs(cur.top - y) > 1 || (cur.right - cur.left) != w || (cur.bottom - cur.top) != h) {
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    }
}

void WbPanel::tick() {
    double now = nowSeconds();
    double dt = lastTick > 0 ? now - lastTick : 0.1;
    lastTick = now;
    if (dt < 0) dt = 0.1;
    if (dt > 1.0) dt = 1.0;

    if (!app || !app->hwnd || !IsWindow(app->hwnd)) {
        wbBubbleHide();
        if (hwnd) ShowWindow(hwnd, SW_HIDE);
        return;
    }

    // 猫咪隐藏 / 全屏自动隐藏时，面板也跟着收起来，别盖在游戏和 PPT 上
    bool catHidden = app->hiddenByFullscreen || !app->isVisible;
    if (catHidden) {
        if (IsWindowVisible(hwnd)) ShowWindow(hwnd, SW_HIDE);
    } else if (!IsWindowVisible(hwnd) && !userClosed) {
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    }

    if (IsWindowVisible(hwnd)) {
        if (data.s.follow) layoutFollowPosition();
        bool needPaint = false;
        // 番茄钟
        if (pomoRunning) {
            pomoRemain -= dt;
            if (pomoRemain <= 0.0) {
                pomoRemain = 0.0;
                advancePomodoroPhase();
            }
            needPaint = true;
        }
        // 每秒重绘一次（倒计时数字 / 呼吸灯）
        double sec = std::floor(now);
        if (sec != lastPaintSecond) {
            lastPaintSecond = sec;
            needPaint = true;
        }
        if (needPaint) InvalidateRect(hwnd, nullptr, FALSE);
    }

    // 跨天：任务留在各自日期（明天照样能看到今天的记录），只跟进「今天」与选中日
    if (data.planToday.size() == 10 && data.planToday != wbTodayString()) {
        if (wbRollPlanDay(data)) {
            pomoDone = 0;
            updateTaskCue();
            if (hwnd) { computeLayout(); placeEdits(); InvalidateRect(hwnd, nullptr, FALSE); }
        }
    }

    // 健康提醒（面板关着也照常提醒）
    if (data.s.remindOn) {
        if (nextRemind <= 0.0) nextRemind = now + data.s.remindMin * 60.0;
        if (now >= nextRemind) fireReminder();
    }

    pullEditTexts();
    flushSave(false);
    wbBubbleTick(now);
}

// -----------------------------------------------------------------------------
// 对外接口（main.cpp 调用）
// -----------------------------------------------------------------------------
inline bool wbIsDarkMode() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
    DWORD val = 1, sz = sizeof(val);
    bool dark = (RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr, (LPBYTE)&val, &sz) == ERROR_SUCCESS && val == 0);
    RegCloseKey(hKey);
    return dark;
}

inline WbPanel* wbEnsure() {
    if (!g_wb) {
        g_wb = new WbPanel();
        wbLoadData(g_wb->data);
        wbRollPlanDay(g_wb->data);
        g_wb->nextRemind = nowSeconds() + g_wb->data.s.remindMin * 60.0;
        if (g_wb->data.s.tab < 0 || g_wb->data.s.tab > 2) g_wb->data.s.tab = 0;
    }
    return g_wb;
}

inline bool toolPanelsIsOpen() {
    return g_wb && g_wb->hwnd && IsWindowVisible(g_wb->hwnd);
}

inline HWND toolPanelsHwnd() {
    return g_wb ? g_wb->hwnd : nullptr;
}

inline void toolPanelsShow(AppState& app, int tab) {
    WbPanel* wb = wbEnsure();
    wb->app = &app;
    wb->open(tab);
}

inline void toolPanelsHide(AppState& app) {
    (void)app;
    if (g_wb) g_wb->close();
}

inline void toolPanelsToggle(AppState& app) {
    if (toolPanelsIsOpen()) {
        toolPanelsHide(app);
    } else {
        toolPanelsShow(app, -1);
    }
}

inline void toolPanelsTick(AppState& app, double now) {
    (void)now;
    WbPanel* wb = wbEnsure();
    wb->app = &app;
    if (wb->hwnd && IsWindowVisible(wb->hwnd)) {
        // 面板自己的 100ms 定时器负责界面与番茄钟，这里只兜底提醒
        return;
    }
    // 面板没开：健康提醒照常工作
    if (!wb->data.s.remindOn) { wbBubbleTick(nowSeconds()); return; }
    if (wb->nextRemind <= 0.0) wb->nextRemind = nowSeconds() + wb->data.s.remindMin * 60.0;
    if (nowSeconds() >= wb->nextRemind) wb->fireReminder();
    wb->flushSave(false);
    wbBubbleTick(nowSeconds());
}

inline bool toolPanelsReminderOn() {
    return g_wb ? g_wb->data.s.remindOn : true;
}

inline void toolPanelsSetReminder(AppState& app, bool on) {
    (void)app;
    WbPanel* wb = wbEnsure();
    wb->data.s.remindOn = on;
    wb->markDirty();
    if (on) wb->nextRemind = nowSeconds() + wb->data.s.remindMin * 60.0;
}

inline void toolPanelsShutdown() {
    wbBubbleDestroy();
    if (g_wb) {
        if (g_wb->hwnd && IsWindow(g_wb->hwnd)) DestroyWindow(g_wb->hwnd);
        g_wb->flushSave(true);
        delete g_wb;
        g_wb = nullptr;
    }
}