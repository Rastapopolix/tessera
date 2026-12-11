/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The plugin window on Windows (gui.h): a child window of the host's, a timer at ~30 Hz, the panel drawn into a DIB.
 * OPEN / SAVE under the keys use the system's file dialogs; a .tsp or a backup dropped on the window opens too. MIDI
 * dragged off is an OLE drag of the clip's file (a DAW's track or Explorer takes a copy). */
#include "gui.h"

#include <cstring>
#include <memory>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <ole2.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <string>
#include <vector>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

namespace
{
const wchar_t *CLASS_NAME = L"TesseraPluginWindow";

// the clip's drag (DoDragDrop): on while the left button is down, a drop when let go, Esc cancels; the system's cursors
struct DropSource : IDropSource
{
    ULONG refs = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override
    {
        if (id == IID_IUnknown || id == IID_IDropSource)
        {
            *out = static_cast<IDropSource *>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }   // (on the stack: the drag's own)
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL esc, DWORD keys) override
    {
        if (esc)
            return DRAGDROP_S_CANCEL;
        return keys & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
extern "C" IMAGE_DOS_HEADER __ImageBase;   // this module (the class belongs to it, not to the host)

class GuiWin32 : public Gui
{
  public:
    explicit GuiWin32(GuiLink *l) : link(l)
    {
        panel.set_shell(l->shell());
        panel.set_keys(l->keys_on());
        panel.set_hover_help(l->hover_help_on());
        panel.set_knob_speed(l->knob_speed());
        panel.set_inks(l->inks());
        panel.set_tracks(l->tracks());
        panel.set_version(tess_version());
        panel.set_tall(l->tall());
        panel.set_expanded(l->expanded());
        pw = panel.width();
        ph = panel.height();
    }
    GuiLink *link;   // this window's instance
    HWND wnd = nullptr;
    Panel panel;
    int wheel_acc = 0, hwheel_acc = 0;   // (WM_MOUSEWHEEL's, WM_MOUSEHWHEEL's deltas not yet a notch)
    std::vector<uint32_t> px = std::vector<uint32_t>(Panel::W_MAX * Panel::H_MAX);
    int pct = 100;          // SIZE in % (75 to 200): the panel drawn at 1:1, stretched to the window
    int pw = Panel::W;      // the panel's width the window has (FM-1 or EXPANDED: panel.width())
    int ph = Panel::H;           // and its height (TALL: Panel::H_TALL)
    tess_view_t view{};
    std::unique_ptr<tess_tracks_t> tracks{new tess_tracks_t()};   // TRACKS (EXPANDED)
    int at(int v) const { return v * 100 / pct; }   // a window pixel at 1:1
    int ax(int x, int y) const { int a, b; panel.to_panel(x, y, pct, a, b); return a; }   // (J8: the screens' own)
    int ay(int x, int y) const { int a, b; panel.to_panel(x, y, pct, a, b); return b; }

    ~GuiWin32() override
    {
        if (wnd)
        {
            KillTimer(wnd, 1);
            DestroyWindow(wnd);
        }
    }

    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto *g = reinterpret_cast<GuiWin32 *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!g)
            return DefWindowProcW(h, msg, wp, lp);
        int x = g->ax(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)), y = g->ay(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        switch (msg)
        {
        case WM_TIMER:
            g->tick();
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            g->paint(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN:
            SetCapture(h);
            SetFocus(h);
            g->panel.set_mods((wp & MK_CONTROL) != 0, (wp & MK_SHIFT) != 0, GetKeyState(VK_MENU) < 0);   // (Ctrl: type a value, Shift: fine)
            g->input(g->panel.down(x, y));
            return 0;
        case WM_RBUTTONDOWN:   // a button or key latched (NOTES' steps: a right-drag, till the button is let go)
            SetCapture(h);
            SetFocus(h);
            g->input(g->panel.latch(x, y));
            return 0;
        case WM_RBUTTONUP:
            g->input(g->panel.right_up(x, y));
            if (!(wp & MK_LBUTTON)) ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE:
            g->panel.set_mods((wp & MK_CONTROL) != 0, (wp & MK_SHIFT) != 0, GetKeyState(VK_MENU) < 0);
            g->input(g->panel.move(x, y));
            g->drag_out();   // (MIDI dragged off: the clip's drag, until let go)
            return 0;
        case WM_LBUTTONUP:
            ReleaseCapture();
            g->input(g->panel.up(x, y));
            g->files();   // (OPEN or SAVE clicked: its dialog, once the button is up)
            return 0;
        case WM_XBUTTONDOWN:   // the mouse's back / forward buttons: BACK and OK
        case WM_XBUTTONUP:
            g->input(g->panel.side_button(GET_XBUTTON_WPARAM(wp) == XBUTTON2, msg == WM_XBUTTONDOWN));
            return TRUE;
        case WM_MOUSEHWHEEL:   // the wheel sideways: the next page (+ right)
        {
            g->hwheel_acc += GET_WHEEL_DELTA_WPARAM(wp);
            int n = g->hwheel_acc / WHEEL_DELTA;
            g->hwheel_acc -= n * WHEEL_DELTA;
            if (n)
                g->input(g->panel.hwheel(n));
            return 0;
        }
        case WM_DROPFILES:
        {
            HDROP d = reinterpret_cast<HDROP>(wp);
            std::vector<std::string> paths;   // (every file dropped, and where: user samples, gui.h gui_drop_files)
            for (UINT i = 0, files = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0); i < files; i++)
            {
                UINT n = DragQueryFileW(d, i, nullptr, 0);
                std::wstring w(n + 1, L'\0');
                DragQueryFileW(d, i, &w[0], n + 1);
                w.resize(n);
                paths.push_back(utf8(w));
            }
            POINT pt{};
            DragQueryPoint(d, &pt);
            DragFinish(d);
            gui_drop_files(g->panel, g->link, g->ax(pt.x, pt.y), g->ay(pt.x, pt.y), paths);
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        case WM_CAPTURECHANGED:
            g->input(g->panel.up(0, 0));
            return 0;
        case WM_SYSKEYDOWN:   // Alt+Up / Alt+Down: TRACK's move (panel.h shortcut); any other, the host's
            if ((wp == VK_UP || wp == VK_DOWN) && GetKeyState(VK_CONTROL) >= 0 && g->panel.shortcut(wp == VK_UP ? '^' : '_'))
                return 0;
            break;
        case WM_KEYDOWN:
        case WM_KEYUP:
        {
            // the computer keyboard (panel.h key): by scan code, as the web simulator does; Ctrl / Alt are the host's
            if (msg == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 && (wp == 'O' || wp == 'S') &&
                g->panel.shortcut((char)wp))   // (the standalone app: Ctrl+O / Ctrl+S, OPEN / SAVE)
            {
                g->files();
                return 0;
            }
            if (msg == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 &&
                (wp == 'C' || wp == 'V' || wp == 'R' || wp == 'M' || wp == 'B' || wp == 'K') &&
                g->panel.shortcut((wp == 'V' || wp == 'R' || wp == 'B') && GetKeyState(VK_SHIFT) < 0 ? (char)(wp + 32) : (char)wp))
                return 0;   // (TRACK: Ctrl+C copies, Ctrl+V pastes, Ctrl+Shift+V the sound alone; Ctrl+R DICE, + Shift MUTATE;
                           // Ctrl+M the page map; Ctrl+B the sound browser, + Shift the SAMPLES browser; Ctrl+K the
                           // command palette)
            if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
                break;
            int sc = (int)(lp >> 16 & 0xFF), code = sc;
            if (msg == WM_KEYDOWN && g->panel.typing())   // NAME open: the character the layout gives, typed
            {
                uint32_t ch = wp == VK_BACK ? TESS_TEXT_BACK : wp == VK_RETURN ? TESS_TEXT_OK : wp == VK_ESCAPE ? TESS_TEXT_CANCEL
                            : wp == VK_LEFT ? TESS_TEXT_LEFT : wp == VK_RIGHT ? TESS_TEXT_RIGHT : wp == VK_DELETE ? TESS_TEXT_DELETE : 0;
                if (!ch)
                {
                    BYTE state[256];
                    WCHAR w[4];
                    if (GetKeyboardState(state) && ToUnicode((UINT)wp, (UINT)sc, state, w, 4, 4) == 1 && w[0] >= 32)
                        ch = w[0];   // (flag 4: the keyboard's dead-key state left alone)
                }
                if (ch && g->panel.text(ch))
                {
                    g->input(true);
                    return 0;
                }
            }
            if (wp == VK_UP) code = Panel::KEY_UP;
            else if (wp == VK_DOWN) code = Panel::KEY_DOWN;
            else if (wp == VK_LEFT) code = Panel::KEY_LEFT;
            else if (wp == VK_RIGHT) code = Panel::KEY_RIGHT;
            else if (wp == VK_PRIOR && (lp >> 24 & 1)) code = Panel::KEY_PGUP;   // (not the keypad's 9 / 3)
            else if (wp == VK_NEXT && (lp >> 24 & 1)) code = Panel::KEY_PGDN;
            else if (lp >> 24 & 1) break;   // (another extended key: not a panel key)
            if (g->panel.key(code, msg == WM_KEYDOWN))
            {
                g->input(true);
                return 0;
            }
            break;
        }
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS | DLGC_WANTARROWS;
        case WM_KILLFOCUS:
            g->input(g->panel.release_keys());
            return 0;
        case WM_MOUSEWHEEL:
        {
            // (WM_MOUSEWHEEL's point is on the screen, not in the window: from lp itself, not x and y, which are
            // scaled to the panel's 1:1 pixels; scaled first, at a SIZE other than 100 the wheel turned whatever
            // was under some other point, often SELECT's knob, Theo 2026-11-27, beta 12)
            POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &p);
            {
                const int cx = p.x;
                p.x = g->ax(cx, p.y), p.y = g->ay(cx, p.y);
            }
            g->wheel_acc += GET_WHEEL_DELTA_WPARAM(wp);   // (a touchpad's small deltas gathered into notches)
            int n = g->wheel_acc / WHEEL_DELTA;
            g->wheel_acc -= n * WHEEL_DELTA;
            g->panel.set_mods((GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) != 0, (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) != 0,
                              GetKeyState(VK_MENU) < 0);
            if (n)
                g->input(g->panel.wheel(p.x, p.y, n));
            return 0;
        }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    static std::string utf8(const std::wstring &w)
    {
        int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        std::string s(n, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
        return s;
    }
    static std::wstring wide(const std::string &s)
    {
        int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
        return w;
    }

    // SAVE's dialog (and the standalone's on quitting: Gui::save_dialog), over owner: the path picked, false if none
    static bool save_dialog_in(HWND owner, const std::string &file_name, std::string &out)
    {
        wchar_t path[MAX_PATH * 4] = {};
        OPENFILENAMEW of{};
        of.lStructSize = sizeof of;
        of.hwndOwner = owner;
        of.lpstrFile = path;
        of.nMaxFile = (DWORD)(sizeof path / sizeof path[0]);
        std::wstring presets = wide(projfile::presets_dir());   // (the DAW's preset browser lists what is saved there)
        if (!presets.empty())
            of.lpstrInitialDir = presets.c_str();
        std::wstring name = wide(file_name);
        wcsncpy(path, name.c_str(), sizeof path / sizeof path[0] - 1);
        of.lpstrFilter = L"Tessera project (*.tsp)\0*.tsp\0";
        of.lpstrDefExt = L"tsp";
        of.lpstrTitle = L"Save the Tessera project";
        of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetSaveFileNameW(&of))
            return false;
        out = utf8(path);
        return true;
    }

    // samples' folder picker (FILE_FOLDER, FILE_RELINK), over owner, from start: the folder picked, false if none
    static bool folder_dialog_in(HWND owner, const std::string &start, const wchar_t *title, std::string &out)
    {
        bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
        bool got = false;
        IFileOpenDialog *d = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))))
        {
            DWORD o = 0;
            d->GetOptions(&o);
            d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
            d->SetTitle(title);
            IShellItem *at = nullptr;
            if (!start.empty() && SUCCEEDED(SHCreateItemFromParsingName(wide(start).c_str(), nullptr, IID_PPV_ARGS(&at))))
                d->SetFolder(at), at->Release();
            IShellItem *it = nullptr;
            if (SUCCEEDED(d->Show(owner)) && SUCCEEDED(d->GetResult(&it)))
            {
                PWSTR w = nullptr;
                if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &w)) && w)
                    out = utf8(w), got = true, CoTaskMemFree(w);
                it->Release();
            }
            d->Release();
        }
        if (com) CoUninitialize();
        return got;
    }

    // MIDI dragged off (panel FILE_MIDI_DRAG): the clip as a file, the shell's data object for it (CF_HDROP and the rest
    // a DAW or Explorer asks for), the system's drag until let go; the button let go after
    void drag_out()
    {
        if (panel.peek_file_request() != Panel::FILE_MIDI_DRAG)
            return;
        panel.take_file_request();
        std::string path, err = link->midi_drag_file(path);
        ReleaseCapture();   // (the drag's own capture from here; WM_CAPTURECHANGED lets the panel's button go)
        input(panel.up(-1, -1));
        if (path.empty())
        {
            panel.note(err);
            return;
        }
        HRESULT ole = OleInitialize(nullptr);   // (the host's thread: most have OLE on already, S_FALSE)
        IShellItem *item = nullptr;
        IDataObject *data = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(wide(path).c_str(), nullptr, IID_PPV_ARGS(&item))) &&
            SUCCEEDED(item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data))))
        {
            DropSource src;
            DWORD effect = DROPEFFECT_NONE;
            HRESULT r = DoDragDrop(data, &src, DROPEFFECT_COPY, &effect);
            panel.note(r == DRAGDROP_S_DROP ? "CLIP DROPPED" : FAILED(r) ? "CANNOT DRAG THE CLIP" : "CLIP NOT DROPPED");
        }
        else
            panel.note("CANNOT DRAG THE CLIP");
        if (data) data->Release();
        if (item) item->Release();
        if (SUCCEEDED(ole))
            OleUninitialize();
        InvalidateRect(wnd, nullptr, FALSE);
    }

    // OPEN or SAVE, if one was clicked: the system's dialog, then the instance opens or saves
    void files()
    {
        int kr = panel.take_keys_request();    // (KEYS ON or OFF: every window's)
        if (kr >= 0)
            link->keys_set(kr == 1);
        int hr = panel.take_hover_request();   // (HOVER HELP ON or OFF: every window's)
        if (hr >= 0)
            link->hover_help_set(hr == 1);
        int sh = panel.take_shell_request();   // (a shell picked: its ink)
        if (sh >= 0)
            link->shell_picked(sh);
        int ink = panel.take_ink_request();    // (an ink picked)
        if (ink >= 0)
            link->ink_picked(ink);
        int req = panel.take_file_request();
        if (req == Panel::FILE_NONE)
            return;
        if (req == Panel::FILE_MANUAL)   // (MANUAL in the menu: the manual's page in the browser)
        {
            ShellExecuteW(nullptr, L"open", wide(Panel::manual_url()).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        if (req == Panel::FILE_MIDI || req == Panel::FILE_MIDI_DRAG)   // (no dialog: the clip goes to Documents/Tessera/
        {                                                                // MIDI)
            panel.note(link->export_midi());
            return;
        }
        if (req == Panel::FILE_FOLDER || req == Panel::FILE_RELINK)   // (samples: a folder)
        {
            std::string p;
            if (folder_dialog_in(GetAncestor(wnd, GA_ROOT), link->sample_folder_now(),
                                 req == Panel::FILE_FOLDER ? L"The sample folder" : L"Find the missing samples in", p))
                panel.note(link->folder_picked(req, p));
            InvalidateRect(wnd, nullptr, FALSE);
            return;
        }
        wchar_t path[MAX_PATH * 4] = {};
        OPENFILENAMEW of{};
        of.lStructSize = sizeof of;
        of.hwndOwner = GetAncestor(wnd, GA_ROOT);
        of.lpstrFile = path;
        of.nMaxFile = (DWORD)(sizeof path / sizeof path[0]);
        std::wstring presets = wide(projfile::presets_dir());   // (the DAW's preset browser lists what is saved there)
        if (!presets.empty())
            of.lpstrInitialDir = presets.c_str();
        if (req == Panel::FILE_OPEN)
        {
            of.lpstrFilter = L"Tessera project or FM-1 backup (*.tsp, *.json)\0*.tsp;*.json\0All files\0*.*\0";
            of.lpstrTitle = L"Open a Tessera project";
            of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&of))
                panel.note(link->open_file(utf8(path)));
        }
        else
        {
            std::string p;
            if (save_dialog_in(of.hwndOwner, gui_save_name(link, req), p))
                panel.note(gui_save(panel, link, req, p));
        }
        InvalidateRect(wnd, nullptr, FALSE);
    }

    void input(bool changed)
    {
        if (changed)
        {
            link->input(panel.input);
            InvalidateRect(wnd, nullptr, FALSE);
        }
    }

    void paint(HDC dc)
    {
        bool t2 = panel.expanded() && link->tracks_view(*tracks);
        panel.draw(px.data(), view, t2 ? tracks.get() : nullptr);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = pw;
        bi.bmiHeader.biHeight = -ph;   // top row first
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        // 100 %: as it is; 200 %: each pixel doubled; any other: GDI's HALFTONE, each pixel the mean of what it covers
        bool soft = pct % 100 != 0;
        SetStretchBltMode(dc, soft ? HALFTONE : COLORONCOLOR);
        if (soft) SetBrushOrgEx(dc, 0, 0, nullptr);
        StretchDIBits(dc, 0, 0, pw * pct / 100, ph * pct / 100, 0, 0, pw, ph, px.data(), &bi,
                      DIB_RGB_COLORS, SRCCOPY);
        Panel::Crisp cr[2];   // (J8: the screens at whole dots, nearest pixel, centred in their place, black round)
        const int ncr = panel.crisp_rects(pct, cr);
        if (ncr)
        {
            SetStretchBltMode(dc, COLORONCOLOR);
            for (int i = 0; i < ncr; i++)
            {
                const Panel::Crisp &c = cr[i];
                RECT box{c.bx, c.by, c.bx + c.bw, c.by + c.bh};
                FillRect(dc, &box, (HBRUSH)GetStockObject(BLACK_BRUSH));
                crisp_px.resize((size_t)c.sw * c.sh);   // (the screen alone, whole: no partial source rect)
                for (int y = 0; y < c.sh; y++)
                    std::memcpy(&crisp_px[(size_t)y * c.sw], &px[(size_t)(c.sy + y) * pw + c.sx], sizeof(uint32_t) * c.sw);
                BITMAPINFO cb = bi;
                cb.bmiHeader.biWidth = c.sw, cb.bmiHeader.biHeight = -c.sh;
                StretchDIBits(dc, c.dx, c.dy, c.sw * c.k / 2, c.sh * c.k / 2, 0, 0, c.sw, c.sh, crisp_px.data(), &cb,
                              DIB_RGB_COLORS, SRCCOPY);
            }
        }
    }
    std::vector<uint32_t> crisp_px;

    bool set_parent(const clap_window_t *w) override
    {
        HINSTANCE inst = reinterpret_cast<HINSTANCE>(&__ImageBase);
        WNDCLASSEXW wc{};
        if (!GetClassInfoExW(inst, CLASS_NAME, &wc))
        {
            wc = {};
            wc.cbSize = sizeof wc;
            wc.lpfnWndProc = proc;
            wc.hInstance = inst;
            wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
            wc.lpszClassName = CLASS_NAME;
            RegisterClassExW(&wc);
        }
        wnd = CreateWindowExW(0, CLASS_NAME, L"Cosmati", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, pw * pct / 100,
                              ph * pct / 100,
                              static_cast<HWND>(w->win32), nullptr, inst, nullptr);
        if (!wnd)
            return false;
        SetWindowLongPtrW(wnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        DragAcceptFiles(wnd, TRUE);
        SetTimer(wnd, 1, 33, nullptr);
        return true;
    }
    void set_scale(int n) override
    {
        if (n < Panel::PCT_MIN || n > Panel::PCT_MAX)
            return;
        pct = n;
        resize();
    }
    // the window at the panel's width (FM-1 or EXPANDED) and SIZE
    void resize()
    {
        panel.set_tall(link->tall());
        panel.set_expanded(link->expanded());
        pw = panel.width();
        ph = panel.height();
        if (wnd)
        {
            SetWindowPos(wnd, nullptr, 0, 0, pw * pct / 100, ph * pct / 100,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(wnd, nullptr, FALSE);
        }
    }
    bool show() override { return wnd && (ShowWindow(wnd, SW_SHOW), true); }
    bool hide() override { return wnd && (ShowWindow(wnd, SW_HIDE), true); }
    // the screen's ink changed since the last frame (not at the window's first): the next window's
    int ink_last = -1;
    void ink_check()
    {
        if (ink_last >= 0 && (int)view.ink != ink_last)
            link->ink_seen((int)view.ink);
        ink_last = (int)view.ink;
    }
    void tick() override
    {
        link->view(view);
        panel.set_midi(link->midi_count());
        panel.set_standalone(link->standalone());
        gui_fm1_tick(panel, link);
        gui_size_tick(panel, link);
        if (panel.width() != pw)   // (MODE, or a shell picked: the window follows)
            resize();
        gui_listen_tick(panel, link);
        gui_gen_tick(panel, link);
        ink_check();
        InvalidateRect(wnd, nullptr, FALSE);
    }
};
}   // namespace

const char *Gui::api() { return CLAP_WINDOW_API_WIN32; }
int Gui::screen_width()
{
    RECT r{};   // (the primary screen's work area: without the taskbar)
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0)) return (int)(r.right - r.left);
    return GetSystemMetrics(SM_CXSCREEN);
}
std::unique_ptr<Gui> Gui::make(const clap_host_t *, GuiLink *link) { return std::make_unique<GuiWin32>(link); }

// the standalone app quitting (gui.h): a Yes / No / Cancel box over the app's window (MessageBox has no Save / Don't
// Save labels; the question says what Yes and No do)
int Gui::ask_save_on_quit(const std::string &name)
{
    std::wstring q = L"Save the changes to " + (name.empty() ? std::wstring(L"this project") : L"\u201C" + GuiWin32::wide(name) + L"\u201D") +
                     L" before quitting?\n\nIf you don't save, the changes since you last opened or saved it are lost.";
    int r = MessageBoxW(GetActiveWindow(), q.c_str(), L"Cosmati", MB_YESNOCANCEL | MB_ICONWARNING | MB_DEFBUTTON1);
    return r == IDYES ? QUIT_SAVE : r == IDNO ? QUIT_DONT : QUIT_CANCEL;
}
bool Gui::save_dialog(const std::string &name, std::string &path) { return GuiWin32::save_dialog_in(GetActiveWindow(), name, path); }
void Gui::tell(const std::string &what) { MessageBoxW(GetActiveWindow(), GuiWin32::wide(what).c_str(), L"Cosmati", MB_OK | MB_ICONERROR); }
