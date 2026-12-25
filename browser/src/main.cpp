// Chalkboard mini: Aurora OS's own browser, written here. The part that understands web pages is WebKit (WPE,
// Debian's package), as Chalkboard on a computer has Chromium inside it; everything around it is ours: the page on
// the top screen with a pointer, the address bar, the keyboard, the trackpad and the tabs on the bottom one.
// WebKit draws each page into plain memory (wpebackend-fdo's shared-memory buffers): no graphics chip is needed, so
// the same program runs on the handheld's two panels (the menu's own screen and button code) and, without them, in
// the build's check, where a script presses the buttons and the screens are kept as pictures.
//   chalkboard-mini [address]                              on the handheld
//   chalkboard-mini --script <file> --out <prefix>         the check: see run() for the script's words
// The buttons: the d-pad moves the pointer, A clicks, B goes back, X the address, Y the keyboard for the page,
// L and R scroll, START the menu (tabs, reload, leave).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>
#include <glib.h>
#include <wayland-server.h>
#include <wpe/webkit.h>
#include <wpe/fdo.h>
#include <wpe/unstable/fdo-shm.h>
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../ui/third_party/stb_image_write.h"
#include "../../ui/src/aurora/draw.h"
#include "../../ui/src/menu/buttons.h"
#include "../../ui/src/menu/screen.h"

using aurora::Key;

namespace {

const int PAGE_W = 640, PAGE_H = 480;	// the page's size: the top screen in the units everything is laid out in
const int MOST_TABS = 4;		// (the handheld has 1 GB for everything)
const float W = aurora::W, H = aurora::H;

double now() { return g_get_monotonic_time() / 1e6; }
uint32_t stamp() { return (uint32_t)(g_get_monotonic_time() / 1000); }

struct App;

struct Tab
{
	App* app = nullptr;
	WebKitWebView* view = nullptr;
	wpe_view_backend_exportable_fdo* exportable = nullptr;
	wpe_view_backend* backend = nullptr;
	std::vector<uint32_t> pixels;	// the page as WebKit drew it last, 0xAARRGGBB
	int w = 0, h = 0;
	bool wantsFrame = false, loading = false;
	double progress = 0;
	std::string title, address;
};

const char* const START_PAGE =
	"<!doctype html><html><head><meta charset='utf-8'><title>Chalkboard mini</title><style>"
	"body{margin:0;font:19px sans-serif;background:#17122e;color:#f3efff}"
	"h1{margin:0;padding:26px 28px 6px;font-size:38px}p{margin:0;padding:0 28px 18px;color:#c4bbe4}"
	".grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:12px;padding:6px 28px}"
	"a{display:block;padding:22px 10px;border-radius:16px;background:#2a2150;color:#f3efff;text-decoration:none;text-align:center;font-weight:bold}"
	"a:hover{background:#ffd86b;color:#17122e}small{display:block;padding:20px 28px;color:#c4bbe4}"
	"</style></head><body><h1>Chalkboard mini</h1><p>Aurora OS's own browser</p><div class='grid'>"
	"<a href='https://duckduckgo.com/'>Search</a><a href='https://en.wikipedia.org/'>Wikipedia</a><a href='https://de.wikipedia.org/'>Wikipedia DE</a>"
	"<a href='https://www.openstreetmap.org/'>Maps</a><a href='https://www.tagesschau.de/'>News</a><a href='https://wttr.in/Berlin'>Weather</a>"
	"</div><small>X types an address &nbsp; A clicks &nbsp; L and R scroll &nbsp; START opens the menu</small></body></html>";

struct App
{
	explicit App(const std::string& assets) : art(assets) {}
	aurora::Art art;
	std::vector<std::unique_ptr<Tab>> tabs;
	std::vector<std::unique_ptr<Tab>> closed;	// kept until the end: WebKit lets go of a page in its own time
	int current = 0;
	float px = PAGE_W / 2, py = PAGE_H / 2;	// the pointer, in the page
	int held[2] = { 0, 0 }, scrolling = 0;		// the d-pad's direction; L (-1) or R (1) held
	double heldSince = 0, lastStep = 0, nextScroll = 0;
	enum Mode { Browse, Address, Text, Menu } mode = Browse;
	std::string typed, notice;
	int row = 1, col = 0, pick = 0;
	bool shift = false, symbols = false, dirty = true, leaving = false;
	// the finger on the bottom screen
	bool finger = false, moved = false;
	float fx = 0, fy = 0, downX = 0, downY = 0;
	WebKitNetworkSession* session = nullptr;
	WebKitSettings* settings = nullptr;

	Tab& tab() { return *tabs[current]; }
	void open(const std::string& address);
	void close(int which);
	void show(int which);
	void go(const std::string& typedAddress);
	void pointer(bool button, bool pressed);
	void wheel(float pixels);
	void character(uint32_t keysym);
	void key(Key k, bool pressed);
	void start();
	void touch(menu::Event::Type type, float x, float y);
	void tick();
	void draw(aurora::Canvas& top, aurora::Canvas& bottom);
	std::vector<std::vector<std::string>> keys() const;
	void keyBox(int r, int c, float& x, float& y, float& w, float& h) const;
	void press();
	std::vector<std::string> menuRows() const;
	void choose(int which);
};

// WebKit has drawn the page: its picture is copied, and the buffer goes back at once
void drawn(void* data, wpe_fdo_shm_exported_buffer* buffer)
{
	Tab* t = (Tab*)data;
	if (!t->app) { wpe_view_backend_exportable_fdo_dispatch_release_shm_exported_buffer(t->exportable, buffer); return; }	// (a closed tab's last picture)
	wl_shm_buffer* shm = wpe_fdo_shm_exported_buffer_get_shm_buffer(buffer);
	const uint32_t format = wl_shm_buffer_get_format(shm);
	if (format == WL_SHM_FORMAT_ARGB8888 || format == WL_SHM_FORMAT_XRGB8888)
	{
		const int w = wl_shm_buffer_get_width(shm), h = wl_shm_buffer_get_height(shm), stride = wl_shm_buffer_get_stride(shm);
		wl_shm_buffer_begin_access(shm);
		const uint8_t* from = (const uint8_t*)wl_shm_buffer_get_data(shm);
		t->w = w; t->h = h;
		t->pixels.resize((size_t)w * h);
		for (int y = 0; y < h; y++) memcpy(&t->pixels[(size_t)y * w], from + (size_t)y * stride, (size_t)w * 4);
		wl_shm_buffer_end_access(shm);
	}
	wpe_view_backend_exportable_fdo_dispatch_release_shm_exported_buffer(t->exportable, buffer);
	t->wantsFrame = true;
	t->app->dirty = true;
}

void changed(WebKitWebView* view, GParamSpec*, gpointer data)
{
	Tab* t = (Tab*)data;
	const char* title = webkit_web_view_get_title(view);
	const char* uri = webkit_web_view_get_uri(view);
	t->title = title ? title : "";
	t->address = uri ? uri : "";
	t->progress = webkit_web_view_get_estimated_load_progress(view);
	t->app->dirty = true;
}
void loading(WebKitWebView*, WebKitLoadEvent event, gpointer data)
{
	Tab* t = (Tab*)data;
	t->loading = event != WEBKIT_LOAD_FINISHED;
	t->app->dirty = true;
}
gboolean loadFailed(WebKitWebView*, WebKitLoadEvent, const char*, GError*, gpointer data)
{
	Tab* t = (Tab*)data;
	t->loading = false;
	t->app->dirty = true;
	return FALSE;	// (WebKit's own page says what went wrong)
}
// a link that wants a window of its own gets a tab (or, with all of them open, this one)
WebKitWebView* wantsWindow(WebKitWebView*, WebKitNavigationAction* action, gpointer data)
{
	Tab* t = (Tab*)data;
	WebKitURIRequest* request = webkit_navigation_action_get_request(action);
	const char* uri = request ? webkit_uri_request_get_uri(request) : nullptr;
	if (uri && *uri) { const std::string address = uri; App* app = t->app; if ((int)app->tabs.size() < MOST_TABS) app->open(address); else webkit_web_view_load_uri(t->view, uri); }
	return nullptr;
}
void crashed(WebKitWebView*, WebKitWebProcessTerminationReason, gpointer data)
{
	Tab* t = (Tab*)data;
	t->app->notice = "The page stopped: START, Reload brings it back";
	t->loading = false;
	t->app->dirty = true;
}

// what was typed, as an address: one as it is, a name with a dot gets https://, anything else is searched for
std::string toAddress(const std::string& typed)
{
	std::string t = typed;
	while (!t.empty() && t.front() == ' ') t.erase(0, 1);
	while (!t.empty() && t.back() == ' ') t.pop_back();
	if (t.empty()) return "";
	if (t.find("://") != std::string::npos || t.compare(0, 6, "about:") == 0) return t;
	if (t.find(' ') == std::string::npos && t.find('.') != std::string::npos) return "https://" + t;
	char* escaped = g_uri_escape_string(t.c_str(), nullptr, TRUE);
	const std::string q = std::string("https://duckduckgo.com/?q=") + escaped;
	g_free(escaped);
	return q;
}

void App::open(const std::string& address)
{
	if ((int)tabs.size() >= MOST_TABS) { notice = "Four tabs are open: close one first"; return; }
	static wpe_view_backend_exportable_fdo_client client = {};
	client.export_shm_buffer = drawn;
	std::unique_ptr<Tab> t(new Tab);
	t->app = this;
	t->exportable = wpe_view_backend_exportable_fdo_create(&client, t.get(), PAGE_W, PAGE_H);
	t->backend = wpe_view_backend_exportable_fdo_get_view_backend(t->exportable);
	// (the page's drawing end belongs to the view from here: it is taken down when the view is, not before)
	WebKitWebViewBackend* backend = webkit_web_view_backend_new(t->backend, (GDestroyNotify)wpe_view_backend_exportable_fdo_destroy, t->exportable);
	t->view = WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW, "backend", backend, "network-session", session, "settings", settings, nullptr));
	g_signal_connect(t->view, "notify::title", G_CALLBACK(changed), t.get());
	g_signal_connect(t->view, "notify::uri", G_CALLBACK(changed), t.get());
	g_signal_connect(t->view, "notify::estimated-load-progress", G_CALLBACK(changed), t.get());
	g_signal_connect(t->view, "load-changed", G_CALLBACK(loading), t.get());
	g_signal_connect(t->view, "load-failed", G_CALLBACK(loadFailed), t.get());
	g_signal_connect(t->view, "create", G_CALLBACK(wantsWindow), t.get());
	g_signal_connect(t->view, "web-process-terminated", G_CALLBACK(crashed), t.get());
	Tab* made = t.get();
	tabs.push_back(std::move(t));
	show((int)tabs.size() - 1);
	if (address.empty()) webkit_web_view_load_html(made->view, START_PAGE, nullptr);
	else webkit_web_view_load_uri(made->view, address.c_str());
}

// the tab that is looked at is the only one WebKit keeps drawing
void App::show(int which)
{
	const uint32_t all = wpe_view_activity_state_visible | wpe_view_activity_state_focused | wpe_view_activity_state_in_window;
	for (size_t i = 0; i < tabs.size(); i++)
	{
		if ((int)i == which) wpe_view_backend_add_activity_state(tabs[i]->backend, all);
		else wpe_view_backend_remove_activity_state(tabs[i]->backend, wpe_view_activity_state_visible | wpe_view_activity_state_focused);
	}
	current = which;
	tab().wantsFrame = true;
	dirty = true;
}

void App::close(int which)
{
	if (which < 0 || which >= (int)tabs.size()) return;
	Tab* t = tabs[which].get();
	g_signal_handlers_disconnect_by_data(t->view, t);
	t->app = nullptr;
	webkit_web_view_try_close(t->view);
	g_object_unref(t->view);
	t->view = nullptr;
	closed.push_back(std::move(tabs[which]));
	tabs.erase(tabs.begin() + which);
	if (tabs.empty()) { open(""); return; }
	show(std::min(which, (int)tabs.size() - 1));
}

void App::go(const std::string& typedAddress)
{
	const std::string address = toAddress(typedAddress);
	if (address.empty()) return;
	if (address == "about:start") webkit_web_view_load_html(tab().view, START_PAGE, nullptr);
	else webkit_web_view_load_uri(tab().view, address.c_str());
}

void App::pointer(bool button, bool pressed)
{
	wpe_input_pointer_event e = {};
	e.type = button ? wpe_input_pointer_event_type_button : wpe_input_pointer_event_type_motion;
	e.time = stamp();
	e.x = (int)px; e.y = (int)py;
	e.button = button ? 1 : 0;
	e.state = button && pressed ? 1 : 0;
	e.modifiers = button && pressed ? wpe_input_pointer_modifier_button1 : 0;
	wpe_view_backend_dispatch_pointer_event(tab().backend, &e);
	dirty = true;
}

// the page moved by this many of its pixels (down is more than 0)
void App::wheel(float pixels)
{
	wpe_input_axis_2d_event e = {};
	e.base.type = (wpe_input_axis_event_type)(wpe_input_axis_event_type_mask_2d | wpe_input_axis_event_type_motion_smooth);
	e.base.time = stamp();
	e.base.x = (int)px; e.base.y = (int)py;
	e.x_axis = 0;
	e.y_axis = -pixels;
	wpe_view_backend_dispatch_axis_event(tab().backend, &e.base);
}

void App::character(uint32_t keysym)
{
	wpe_input_keyboard_event e = {};
	e.time = stamp();
	e.key_code = keysym;
	e.pressed = true;
	wpe_view_backend_dispatch_keyboard_event(tab().backend, &e);
	e.pressed = false;
	wpe_view_backend_dispatch_keyboard_event(tab().backend, &e);
}

std::vector<std::vector<std::string>> App::keys() const
{
	std::vector<std::vector<std::string>> k;
	if (symbols)
		k = {{"!", "?", "#", "$", "%", "&", "*", "(", ")", "="}, {"-", "_", "+", "/", ":", ";", "'", "\"", "<", ">"},
			{"\xc3\xa4", "\xc3\xb6", "\xc3\xbc", "\xc3\x9f", "\xe2\x82\xac", "[", "]", "{", "}"}, {"~", "^", "|", "\\", "`"}};
	else
		for (const char* r : {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm,./"})
		{
			std::vector<std::string> out;
			for (const char* c = r; *c; c++) out.push_back(std::string(1, shift ? (char)toupper((unsigned char)*c) : *c));
			k.push_back(out);
		}
	k.push_back({ shift ? "abc" : "ABC", symbols ? "123" : "#+=", "Space", "Delete", mode == Address ? "Go" : "Enter", "Close" });
	return k;
}

void App::keyBox(int r, int c, float& x, float& y, float& w, float& h) const
{
	const int n = (int)keys()[r].size();
	w = r == 4 ? 100 : 58;
	const float step = w + 4;
	x = (W - (n * step - 4)) / 2 + c * step;
	y = 130 + r * 62;
	h = 54;
}

void dropLast(std::string& s)
{
	if (s.empty()) return;
	size_t at = s.size() - 1;
	while (at > 0 && ((unsigned char)s[at] & 0xc0) == 0x80) at--;
	s.erase(at);
}

void App::press()
{
	const std::string k = keys()[row][col];
	const bool page = mode == Text;
	if (row < 4)
	{
		if (page) { const std::vector<uint32_t> cp = aurora::points(k); if (!cp.empty()) character(cp[0] < 0x80 ? cp[0] : 0x01000000u | cp[0]); }
		else if (typed.size() < 2000) typed += k;
		shift = false;
	}
	else if (col == 0) shift = !shift;
	else if (col == 1) symbols = !symbols;
	else if (col == 2) { if (page) character(' '); else typed += ' '; }
	else if (col == 3) { if (page) character(0xff08); else dropLast(typed); }
	else if (col == 4) { if (page) character(0xff0d); else { go(typed); mode = Browse; } }
	else mode = Browse;
	dirty = true;
}

std::vector<std::string> App::menuRows() const
{
	std::vector<std::string> rows;
	for (size_t i = 0; i < tabs.size(); i++)
		rows.push_back(std::string((int)i == current ? "> " : "") + (tabs[i]->title.empty() ? (tabs[i]->address.empty() ? "New tab" : tabs[i]->address) : tabs[i]->title));
	rows.insert(rows.end(), { "New tab", "Close this tab", "Reload", "Start page", "Leave Chalkboard mini" });
	return rows;
}

void App::choose(int which)
{
	const int n = (int)tabs.size();
	mode = Browse;
	if (which < n) show(which);
	else if (which == n) open("");
	else if (which == n + 1) close(current);
	else if (which == n + 2) webkit_web_view_reload(tab().view);
	else if (which == n + 3) go("about:start");
	else leaving = true;
	dirty = true;
}

void App::start()
{
	notice.clear();
	if (mode == Address) { go(typed); mode = Browse; }
	else if (mode == Menu) mode = Browse;
	else { mode = Menu; pick = current; }
	dirty = true;
}

void App::key(Key k, bool pressed)
{
	const bool arrow = k == Key::Up || k == Key::Down || k == Key::Left || k == Key::Right;
	if (!pressed)
	{
		if (k == Key::Left || k == Key::Right) held[0] = 0;
		if (k == Key::Up || k == Key::Down) held[1] = 0;
		if (k == Key::L || k == Key::R) scrolling = 0;
		if (k == Key::A && mode == Browse) pointer(true, false);
		return;
	}
	notice.clear();
	dirty = true;
	if (mode == Address || mode == Text)
	{
		if (k == Key::Up) row = (row + 4) % 5;
		if (k == Key::Down) row = (row + 1) % 5;
		const int n = (int)keys()[row].size();
		col = std::min(col, n - 1);
		if (k == Key::Left) col = (col + n - 1) % n;
		if (k == Key::Right) col = (col + 1) % n;
		if (k == Key::A) press();
		if (k == Key::Y) shift = !shift;
		if (k == Key::X) mode = Browse;
		if (k == Key::B) { if (mode == Text) character(0xff08); else if (typed.empty()) mode = Browse; else dropLast(typed); }
		if (mode != Browse) col = std::min(col, (int)keys()[row].size() - 1);
		return;
	}
	if (mode == Menu)
	{
		const int n = (int)menuRows().size();
		if (k == Key::Up) pick = (pick + n - 1) % n;
		if (k == Key::Down) pick = (pick + 1) % n;
		if (k == Key::A) choose(pick);
		if (k == Key::B) mode = Browse;
		return;
	}
	if (arrow)
	{
		if (k == Key::Left || k == Key::Right) held[0] = k == Key::Left ? -1 : 1;
		else held[1] = k == Key::Up ? -1 : 1;
		heldSince = lastStep = now();
		// (a tap moves it a little at once; held, tick() carries on)
		px = std::max(0.f, std::min((float)PAGE_W - 1, px + held[0] * 4.f * (k == Key::Left || k == Key::Right)));
		py = std::max(0.f, std::min((float)PAGE_H - 1, py + held[1] * 4.f * (k == Key::Up || k == Key::Down)));
		pointer(false, false);
	}
	else if (k == Key::A) pointer(true, true);
	else if (k == Key::B) { if (webkit_web_view_can_go_back(tab().view)) webkit_web_view_go_back(tab().view); else notice = "Nothing to go back to"; }
	else if (k == Key::X) { mode = Address; typed.clear(); row = 1; col = 0; shift = symbols = false; }
	else if (k == Key::Y) { mode = Text; row = 1; col = 0; shift = symbols = false; }
	else if (k == Key::L || k == Key::R) { scrolling = k == Key::L ? -1 : 1; wheel(scrolling * 120.f); nextScroll = now() + .25; }
}

struct Box { const char* name; float x, y, w, h; };
const Box BAR[] = {{"Back", 16, 10, 84, 56}, {"Next", 106, 10, 84, 56}, {"Again", 196, 10, 84, 56}, {"Address", 286, 10, 252, 56}, {"Menu", 544, 10, 80, 56}};
const Box PAD = {"Pad", 16, 78, 520, 322}, STRIP = {"Scroll", 544, 78, 80, 322};
const Box FOOT[] = {{"Keyboard", 16, 412, 196, 56}, {"Start page", 222, 412, 196, 56}, {"Tabs", 428, 412, 196, 56}};
bool in(const Box& b, float x, float y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

void App::touch(menu::Event::Type type, float x, float y)
{
	dirty = true;
	if (type == menu::Event::TouchDown) { finger = true; moved = false; fx = downX = x; fy = downY = y; return; }
	if (!finger) return;
	if (type == menu::Event::TouchMove)
	{
		const float dx = x - fx, dy = y - fy;
		if (std::fabs(x - downX) + std::fabs(y - downY) > 8) moved = true;
		if (mode == Browse && in(PAD, downX, downY))
		{
			// the pad: the pointer follows the finger, a little faster than it
			px = std::max(0.f, std::min((float)PAGE_W - 1, px + dx * 1.3f));
			py = std::max(0.f, std::min((float)PAGE_H - 1, py + dy * 1.3f));
			pointer(false, false);
		}
		else if (mode == Browse && in(STRIP, downX, downY)) wheel(-dy * 2.5f);	// the page goes with the finger
		fx = x; fy = y;
		return;
	}
	finger = false;
	if (moved) return;
	notice.clear();
	// a tap
	if (mode == Address || mode == Text)
	{
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float bx, by, w, h;
				keyBox(r, c, bx, by, w, h);
				if (x >= bx && x < bx + w && y >= by && y < by + h) { row = r; col = c; press(); return; }
			}
		return;
	}
	if (mode == Menu)
	{
		const int i = y >= 16 ? (int)((y - 16) / 50) : -1;
		if (i >= 0 && i < (int)menuRows().size()) { if (i == pick) choose(i); else pick = i; }
		return;
	}
	if (in(PAD, x, y)) { pointer(true, true); pointer(true, false); return; }
	for (const Box& b : BAR)
		if (in(b, x, y))
		{
			const std::string n = b.name;
			if (n == "Back") key(Key::B, true);
			else if (n == "Next") { if (webkit_web_view_can_go_forward(tab().view)) webkit_web_view_go_forward(tab().view); }
			else if (n == "Again") webkit_web_view_reload(tab().view);
			else if (n == "Address") key(Key::X, true);
			else start();
		}
	for (const Box& b : FOOT)
		if (in(b, x, y))
		{
			const std::string n = b.name;
			if (n == "Keyboard") key(Key::Y, true);
			else if (n == "Start page") go("about:start");
			else start();
		}
}

void App::tick()
{
	const double t = now();
	if (mode == Browse && (held[0] || held[1]))
	{
		// held, the pointer gathers speed: slow for a small link, quick across the page
		const float speed = std::min(520.f, 90.f + (float)(t - heldSince) * 700.f);
		const float step = speed * (float)(t - lastStep);
		lastStep = t;
		px = std::max(0.f, std::min((float)PAGE_W - 1, px + held[0] * step));
		py = std::max(0.f, std::min((float)PAGE_H - 1, py + held[1] * step));
		pointer(false, false);
	}
	if (mode == Browse && scrolling && t >= nextScroll) { wheel(scrolling * 90.f); nextScroll = t + .07; }
	Tab& tb = tab();
	if (tb.wantsFrame) { tb.wantsFrame = false; wpe_view_backend_exportable_fdo_dispatch_frame_complete(tb.exportable); }
}

void App::draw(aurora::Canvas& top, aurora::Canvas& bottom)
{
	using namespace aurora;
	Tab& t = tab();
	// the page, made as large as the screen
	if (t.w > 0 && t.h > 0)
	{
		for (int y = 0; y < top.h; y++)
		{
			const uint32_t* from = &t.pixels[(size_t)(y * t.h / top.h) * t.w];
			uint32_t* to = &top.px[(size_t)y * top.w];
			for (int x = 0; x < top.w; x++) to[x] = 0xff000000u | from[x * t.w / top.w];
		}
	}
	else
	{
		art.background(top, art.topBg);
		art.text(top, art.heavy, "Chalkboard mini", W / 2, 200, 40, INK, 1);
	}
	Pen tp(top);
	if (t.loading) tp.box(0, 0, W * (float)std::max(.05, t.progress), 5, 0, ACCENT);
	if (mode == Browse || mode == Text)
	{
		// the pointer: a dot with a dark edge, readable on any page
		tp.box(px - 7, py - 7, 14, 14, 7, 0xff17122e);
		tp.box(px - 5, py - 5, 10, 10, 5, 0xffffd86b);
	}
	if (!notice.empty())
	{
		tp.box(40, H - 70, W - 80, 46, 14, 0xe617122e, 2, ACCENT);
		art.text(top, art.bold, notice, W / 2, H - 58, 18, INK, 1, W - 110);
	}

	Pen p(bottom);
	art.background(bottom, art.bottomBg);
	auto button = [&](const Box& b, const std::string& name, bool on = false)
	{
		p.box(b.x, b.y, b.w, b.h, 14, on ? 0x55ffd86b : 0x24ffffff, on ? 3 : 1, on ? ACCENT : 0x26ffffff);
		art.text(bottom, art.heavy, name, b.x + b.w / 2, b.y + b.h / 2 - 11, 19, INK, 1, b.w - 14);
	};
	if (mode == Address || mode == Text)
	{
		p.box(16, 22, W - 32, 76, 16, 0x24ffffff, 2, ACCENT);
		art.text(bottom, art.bold, mode == Address ? "Address or what to look for" : "Typing into the page: click a field first", 32, 30, 15, SUB);
		art.text(bottom, art.heavy, mode == Address ? typed + "_" : (t.title.empty() ? t.address : t.title), 32, 56, 22, INK, 0, W - 64);
		const auto all = keys();
		for (int r = 0; r < (int)all.size(); r++)
			for (int c = 0; c < (int)all[r].size(); c++)
			{
				float x, y, w, h;
				keyBox(r, c, x, y, w, h);
				const bool on = r == row && c == col;
				p.box(x, y, w, h, 12, on ? 0x55ffd86b : 0x24ffffff, on ? 3 : 1, on ? ACCENT : 0x26ffffff);
				art.text(bottom, art.heavy, all[r][c], x + w / 2, y + 13, r == 4 ? 18 : 24, INK, 1, w - 8);
			}
		return;
	}
	if (mode == Menu)
	{
		const std::vector<std::string> rows = menuRows();
		for (int i = 0; i < (int)rows.size(); i++)
		{
			const bool on = i == pick, isTab = i < (int)tabs.size();
			p.box(16, 16 + i * 50, W - 32, 44, 14, on ? 0x44ffd86b : isTab ? 0x30ffffff : 0x1cffffff, on ? 3 : 1, on ? ACCENT : 0x26ffffff);
			art.text(bottom, art.heavy, rows[i], 34, 26 + i * 50, 19, INK, 0, W - 70);
		}
		return;
	}
	for (const Box& b : BAR)
	{
		const std::string n = b.name;
		if (n == "Address")
		{
			p.box(b.x, b.y, b.w, b.h, 14, 0x24ffffff, 1, 0x26ffffff);
			std::string a = t.address;
			if (a.compare(0, 8, "https://") == 0) a.erase(0, 8);
			art.text(bottom, art.bold, a.empty() || a == "about:blank" ? "X: type an address" : a, b.x + 14, b.y + 18, 17, INK, 0, b.w - 28);
		}
		else button(b, n);
	}
	p.box(PAD.x, PAD.y, PAD.w, PAD.h, 20, 0x14ffffff, 1, 0x26ffffff);
	art.text(bottom, art.bold, "Slide to move the pointer, tap to click", PAD.x + PAD.w / 2, PAD.y + PAD.h / 2 - 22, 18, SUB, 1, PAD.w - 30);
	art.text(bottom, art.bold, t.title, PAD.x + PAD.w / 2, PAD.y + PAD.h / 2 + 8, 17, SUB, 1, PAD.w - 30);
	p.box(STRIP.x, STRIP.y, STRIP.w, STRIP.h, 20, 0x14ffffff, 1, 0x26ffffff);
	art.text(bottom, art.bold, "Scroll", STRIP.x + STRIP.w / 2, STRIP.y + STRIP.h / 2 - 10, 17, SUB, 1);
	for (const Box& b : FOOT) button(b, std::string(b.name) == "Tabs" ? "Tabs (" + std::to_string(tabs.size()) + ")" : b.name);
}

bool savePicture(const aurora::Canvas& c, const std::string& path)
{
	std::vector<unsigned char> rgba(c.px.size() * 4);
	for (size_t i = 0; i < c.px.size(); i++) { rgba[i * 4] = c.px[i] >> 16; rgba[i * 4 + 1] = c.px[i] >> 8; rgba[i * 4 + 2] = c.px[i]; rgba[i * 4 + 3] = 255; }
	return stbi_write_png(path.c_str(), c.w, c.h, 4, rgba.data(), c.w * 4) != 0;
}

void pump(App& app, double seconds)
{
	const double until = now() + seconds;
	do
	{
		while (g_main_context_iteration(nullptr, FALSE)) {}
		app.tick();
		usleep(4000);
	} while (now() < until);
}

// The check's script, a line each:
//   open <address>          wait <seconds>          key <up|down|left|right|a|b|x|y|l|r> [times]     start
//   hold <key> <seconds>    tap <x> <y>             drag <x1> <y1> <x2> <y2>   (the bottom screen, 640x480 units)
//   point <x> <y>           the pointer put there (the page's units)
//   shot <name>             <prefix><name>-top.png and -bottom.png
//   expect title|address|notice|typed <text>        the tab's title (address, the notice, the address typed) has this in it
//   expect tabs <n>         expect mode <browse|address|text|menu>
int run(App& app, const std::string& script, const std::string& out)
{
	std::ifstream f(script);
	if (!f) { fprintf(stderr, "chalkboard-mini: no script %s\n", script.c_str()); return 2; }
	aurora::Canvas top(1024, 768), bottom(1024, 768);
	int failed = 0, line = 0;
	auto keyOf = [](const std::string& n, Key& k)
	{
		const char* names[] = {"up", "down", "left", "right", "a", "b", "y", "l", "r", "x"};
		const Key keys[] = {Key::Up, Key::Down, Key::Left, Key::Right, Key::A, Key::B, Key::Y, Key::L, Key::R, Key::X};
		for (int i = 0; i < 10; i++) if (n == names[i]) { k = keys[i]; return true; }
		return false;
	};
	for (std::string text; std::getline(f, text);)
	{
		line++;
		std::istringstream in(text);
		std::string word;
		if (!(in >> word) || word[0] == '#') continue;
		if (word == "open") { std::string a; in >> a; app.go(a); }
		else if (word == "wait") { double s = 1; in >> s; pump(app, s); }
		else if (word == "start") { app.start(); pump(app, .05); }
		else if (word == "key" || word == "hold")
		{
			std::string n; double amount = 1; Key k;
			in >> n >> amount;
			if (!keyOf(n, k)) { printf("FAIL line %d: no key %s\n", line, n.c_str()); failed++; continue; }
			if (word == "hold") { app.key(k, true); pump(app, amount); app.key(k, false); pump(app, .05); }
			else for (int i = 0; i < (int)amount; i++) { app.key(k, true); pump(app, .03); app.key(k, false); pump(app, .03); }
		}
		else if (word == "tap") { float x = 0, y = 0; in >> x >> y; app.touch(menu::Event::TouchDown, x, y); pump(app, .03); app.touch(menu::Event::TouchUp, x, y); pump(app, .05); }
		else if (word == "drag")
		{
			float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
			in >> x1 >> y1 >> x2 >> y2;
			app.touch(menu::Event::TouchDown, x1, y1);
			for (int i = 1; i <= 10; i++) { app.touch(menu::Event::TouchMove, x1 + (x2 - x1) * i / 10, y1 + (y2 - y1) * i / 10); pump(app, .02); }
			app.touch(menu::Event::TouchUp, x2, y2);
			pump(app, .05);
		}
		else if (word == "point") { in >> app.px >> app.py; app.pointer(false, false); pump(app, .05); }
		else if (word == "shot")
		{
			std::string n; in >> n;
			pump(app, .2);
			app.draw(top, bottom);
			if (!savePicture(top, out + n + "-top.png") || !savePicture(bottom, out + n + "-bottom.png")) { printf("FAIL line %d: the pictures couldn't be written\n", line); failed++; }
		}
		else if (word == "expect")
		{
			std::string what, want;
			in >> what;
			std::getline(in, want);
			while (!want.empty() && want.front() == ' ') want.erase(0, 1);
			std::string have;
			if (what == "title") have = app.tab().title;
			else if (what == "address") have = app.tab().address;
			else if (what == "notice") have = app.notice;
			else if (what == "typed") have = app.typed;
			else if (what == "tabs") have = std::to_string(app.tabs.size());
			else if (what == "mode") have = app.mode == App::Browse ? "browse" : app.mode == App::Address ? "address" : app.mode == App::Text ? "text" : "menu";
			const bool ok = what == "tabs" || what == "mode" ? have == want : have.find(want) != std::string::npos;
			printf("%s line %d: %s is '%s'%s\n", ok ? "ok" : "FAIL", line, what.c_str(), have.c_str(), ok ? "" : (" (wanted '" + want + "')").c_str());
			if (!ok) failed++;
		}
		else { printf("FAIL line %d: no such word: %s\n", line, word.c_str()); failed++; }
	}
	printf(failed ? "chalkboard-mini: %d checks failed\n" : "chalkboard-mini: all checks passed\n", failed);
	return failed ? 1 : 0;
}

std::string env(const char* name, const char* otherwise) { const char* v = getenv(name); return v && *v ? v : otherwise; }

}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IOLBF, 0);	// (what the check says is read while it runs, and after a crash)
	std::string script, out, first;
	for (int i = 1; i < argc; i++)
	{
		const std::string a = argv[i];
		if (a == "--script" && i + 1 < argc) script = argv[++i];
		else if (a == "--out" && i + 1 < argc) out = argv[++i];
		else first = a;
	}
	if (!wpe_loader_init("libWPEBackend-fdo-1.0.so.1") || !wpe_fdo_initialize_shm())
	{
		fprintf(stderr, "chalkboard-mini: WebKit's drawing backend couldn't start\n");
		return 1;
	}
	App app(env("CHALKBOARD_ASSETS", "/usr/share/banana/themes/aurora"));
	// what it keeps between visits (cookies: staying logged in) is on the card; what it only caches is not kept at all
	const std::string data = env("CHALKBOARD_DATA", "/data/banana/chalkboard-mini"), cache = env("CHALKBOARD_CACHE", "/run/banana/chalkboard-mini");
	mkdir(data.c_str(), 0700);
	mkdir(cache.c_str(), 0700);
	app.session = webkit_network_session_new(data.c_str(), cache.c_str());
	webkit_cookie_manager_set_persistent_storage(webkit_network_session_get_cookie_manager(app.session), (data + "/cookies.sqlite").c_str(), WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
	app.settings = webkit_settings_new();
	webkit_settings_set_enable_webgl(app.settings, FALSE);		// (no graphics chip in this drawing)
	webkit_settings_set_enable_page_cache(app.settings, FALSE);	// (pages kept for Back cost memory the handheld hasn't got)
	app.open(first);

	if (!script.empty()) return run(app, script, out);

	menu::Screen screen;
	std::string err;
	for (int tries = 0; !screen.open(env("BANANA_TOP", "DSI-2"), err); tries++)
	{
		if (tries >= 100) { fprintf(stderr, "chalkboard-mini: %s\n", err.c_str()); return 1; }
		usleep(50000);
	}
	menu::Buttons buttons;
	const std::string touch = env("BANANA_TOUCH", "fe5e0000.i2c");
	buttons.open(touch);
	aurora::Canvas top(screen.width(), screen.height()), bottom(screen.width(), screen.height());
	double rescan = now() + 3;
	while (!app.leaving)
	{
		while (g_main_context_iteration(nullptr, FALSE)) {}
		std::vector<pollfd> p;
		p.push_back({ screen.fd(), POLLIN, 0 });
		for (int fd : buttons.fds()) p.push_back({ fd, POLLIN, 0 });
		poll(p.data(), p.size(), 6);
		if (p[0].revents & POLLIN) screen.events();
		bool gone = false;
		for (size_t i = 1; i < p.size(); i++)
		{
			if (p[i].revents & (POLLERR | POLLHUP)) gone = true;
			if (!(p[i].revents & POLLIN)) continue;
			buttons.read(p[i].fd, [&](const menu::Event& e)
			{
				if (e.type == menu::Event::Press) app.key(e.key, true);
				else if (e.type == menu::Event::Release) app.key(e.key, false);
				else if (e.type == menu::Event::Start) app.start();
				else app.touch(e.type, e.x * W, e.y * H);
			});
		}
		// a controller that came or went
		if (gone || (buttons.fds().empty() && now() >= rescan)) { buttons.open(touch); rescan = now() + 3; }
		app.tick();
		if (app.dirty && !screen.busy())
		{
			app.draw(top, bottom);
			const uint32_t* const both[2] = { top.px.data(), bottom.px.data() };
			if (screen.show(both)) app.dirty = false;
		}
	}
	return 0;
}
