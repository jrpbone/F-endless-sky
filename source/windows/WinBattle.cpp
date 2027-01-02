/* WinBattle.cpp
Copyright (c) 2026 by John Ralph P. Bone

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#include "WinBattle.h"

#include "../Files.h"
#include "../Logger.h"
#include "../ShipDecks.h"

#include <windows.h>

#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>

#include <WebView2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <set>
#include <system_error>
#include <vector>

using namespace std;

namespace WebView2Parts {
	// Newer parts of WebView2 that are not in the kit. The order of the functions matters.
	// This must not be an anonymous namespace. Nothing in the game implements these classes, so the
	// compiler would think that nobody does, and remove every call.
	class WebView3 : public ICoreWebView2 {
	public:
		virtual HRESULT STDMETHODCALLTYPE AddResponseReceived(void *handler, void *token) = 0;
		virtual HRESULT STDMETHODCALLTYPE RemoveResponseReceived(EventRegistrationToken token) = 0;
		virtual HRESULT STDMETHODCALLTYPE NavigateWithRequest(void *request) = 0;
		virtual HRESULT STDMETHODCALLTYPE AddContentLoaded(void *handler, void *token) = 0;
		virtual HRESULT STDMETHODCALLTYPE RemoveContentLoaded(EventRegistrationToken token) = 0;
		virtual HRESULT STDMETHODCALLTYPE GetCookieManager(void **manager) = 0;
		virtual HRESULT STDMETHODCALLTYPE GetEnvironment(void **environment) = 0;
		virtual HRESULT STDMETHODCALLTYPE TrySuspend(void *handler) = 0;
		virtual HRESULT STDMETHODCALLTYPE Resume() = 0;
		virtual HRESULT STDMETHODCALLTYPE IsSuspended(BOOL *isSuspended) = 0;
		// Kind 0 denies other pages to read the files, and 1 allows it.
		virtual HRESULT STDMETHODCALLTYPE MapFolder(LPCWSTR host, LPCWSTR folder, int kind) = 0;
		virtual HRESULT STDMETHODCALLTYPE UnmapFolder(LPCWSTR host) = 0;
	};
	class Settings3 : public ICoreWebView2Settings {
	public:
		virtual HRESULT STDMETHODCALLTYPE GetUserAgent(LPWSTR *text) = 0;
		virtual HRESULT STDMETHODCALLTYPE SetUserAgent(LPCWSTR text) = 0;
		virtual HRESULT STDMETHODCALLTYPE GetBrowserKeys(BOOL *isOn) = 0;
		virtual HRESULT STDMETHODCALLTYPE SetBrowserKeys(BOOL isOn) = 0;
	};
}

using WebView2Parts::Settings3;
using WebView2Parts::WebView3;

namespace {
	// These addresses do not exist. The files of the battle and the songs answer to them.
	const wstring BATTLE_HOST = L"battle.example";
	const wstring SONG_HOST = L"songs.example";
	const wstring DECK_HOST = L"decks.example";
	// If the battle does not get ready in this time, the old boarding screen takes over.
	constexpr chrono::seconds PATIENCE{90};

	// The kit does not name these ids for MinGW.
	constexpr IID IID_ENVIRONMENT_HANDLER
		= {0x4e8a3389, 0xc9d8, 0x4bd2, {0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d}};
	constexpr IID IID_CONTROLLER_HANDLER
		= {0x6c4819f3, 0xc9b7, 0x4260, {0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c}};
	constexpr IID IID_MESSAGE_HANDLER
		= {0x57213f19, 0x00e6, 0x49fa, {0x8e, 0x07, 0x89, 0x8e, 0xa0, 0x1e, 0xcb, 0xd2}};
	constexpr IID IID_FAILED_HANDLER
		= {0x79e0aea4, 0x990b, 0x42d9, {0xaa, 0x1d, 0x0f, 0xcc, 0x2e, 0x5b, 0xc7, 0xf1}};
	constexpr IID IID_SCRIPT_HANDLER
		= {0xb99369f3, 0x9b11, 0x47b5, {0xbc, 0x6f, 0x8e, 0x78, 0x95, 0xfc, 0xea, 0x17}};
	constexpr IID IID_NEW_WINDOW_HANDLER
		= {0xd4c185fe, 0xc81c, 0x4989, {0x97, 0xaf, 0x2d, 0x3f, 0xa7, 0xab, 0x56, 0x51}};
	constexpr IID IID_WEBVIEW_3
		= {0xa0d6df20, 0x3b92, 0x416d, {0xaa, 0x0c, 0x43, 0x7a, 0x9c, 0x72, 0x78, 0x57}};
	constexpr IID IID_SETTINGS_3
		= {0xfdb5ab74, 0xaf33, 0x4854, {0x84, 0xf0, 0x0a, 0x63, 0x1d, 0xeb, 0x5e, 0xba}};

	// Calls a function when WebView2 has something to say.
	template<class Interface, const IID &ID, class First, class Second>
	class Handler final : public Interface {
	public:
		using Function = function<void(First, Second)>;
		explicit Handler(Function action) : action(std::move(action)) {}
		virtual ~Handler() = default;

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **object) override
		{
			if(!object)
				return E_POINTER;
			if(IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, ID))
			{
				*object = static_cast<Interface *>(this);
				AddRef();
				return S_OK;
			}
			*object = nullptr;
			return E_NOINTERFACE;
		}
		ULONG STDMETHODCALLTYPE AddRef() override { return ++count; }
		ULONG STDMETHODCALLTYPE Release() override
		{
			const ULONG left = --count;
			if(!left)
				delete this;
			return left;
		}
		HRESULT STDMETHODCALLTYPE Invoke(First first, Second second) override
		{
			action(first, second);
			return S_OK;
		}

	private:
		atomic<ULONG> count = 1;
		Function action;
	};
	using EnvironmentHandler = Handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
		IID_ENVIRONMENT_HANDLER, HRESULT, ICoreWebView2Environment *>;
	using ControllerHandler = Handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
		IID_CONTROLLER_HANDLER, HRESULT, ICoreWebView2Controller *>;
	using MessageHandler = Handler<ICoreWebView2WebMessageReceivedEventHandler,
		IID_MESSAGE_HANDLER, ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *>;
	using FailedHandler = Handler<ICoreWebView2ProcessFailedEventHandler,
		IID_FAILED_HANDLER, ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *>;
	using ScriptHandler = Handler<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler,
		IID_SCRIPT_HANDLER, HRESULT, LPCWSTR>;
	using NewWindowHandler = Handler<ICoreWebView2NewWindowRequestedEventHandler,
		IID_NEW_WINDOW_HANDLER, ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *>;

	// Everything about the battle that is open.
	HWND window = nullptr;
	// If the game fills the whole screen, the graphics driver puts its picture directly on the
	// screen, and nothing that is inside the window can be seen. The battle then needs its own window.
	HWND cover = nullptr;
	ICoreWebView2Environment *environment = nullptr;
	ICoreWebView2Controller *controller = nullptr;
	string request;
	string result;
	// A checkpoint. If the page crashes, the next one goes on from there.
	string save;
	// What the page sent while the player flies from his deck.
	string received;
	bool isRunning = false;
	bool isReady = false;
	// The page waits behind the game, with everything that it has loaded.
	bool isParked = false;
	int crashes = 0;
	// Every page has a number, so that a late answer for an older one is ignored.
	int page = 0;
	chrono::steady_clock::time_point started;
	RECT bounds = {};

	wstring Wide(const string &text)
	{
		const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), text.size(), nullptr, 0);
		wstring out(size, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, text.data(), text.size(), out.data(), size);
		return out;
	}

	string Narrow(const wstring &text)
	{
		const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), text.size(), nullptr, 0, nullptr, nullptr);
		string out(size, '\0');
		WideCharToMultiByte(CP_UTF8, 0, text.data(), text.size(), out.data(), size, nullptr, nullptr);
		return out;
	}

	void Note(const string &text)
	{
		Logger::Log("Battle: " + text, Logger::Level::INFO);
	}

	string Code(HRESULT code)
	{
		char text[16];
		snprintf(text, sizeof(text), "0x%08lx", static_cast<unsigned long>(code));
		return text;
	}

	// Write a text so that a script can contain it.
	string Quote(const string &text)
	{
		string out = "\"";
		for(const char c : text)
		{
			if(c == '"' || c == '\\')
				(out += '\\') += c;
			else if(static_cast<unsigned char>(c) < 32)
			{
				char code[8];
				snprintf(code, sizeof(code), "\\u%04x", c);
				out += code;
			}
			else
				out += c;
		}
		return out + '"';
	}

	filesystem::path BattleFolder()
	{
		filesystem::path folder = Files::Resources() / "battle";
		// If the game was not installed, the files are still where Android needs them.
		if(!Files::Exists(folder / "index.html"))
			folder = Files::Resources() / "android/app/src/main/assets/battle";
		return folder;
	}

	filesystem::path SongFolder()
	{
		return Files::Config() / "songs";
	}

	HMODULE Loader()
	{
		static const HMODULE loader = LoadLibraryW(L"WebView2Loader.dll");
		return loader;
	}

	template<class Function>
	Function Find(const char *name)
	{
		return Loader() ? reinterpret_cast<Function>(reinterpret_cast<void *>(GetProcAddress(Loader(), name))) : nullptr;
	}

	// Nearly every computer with Windows 10 or 11 has WebView2.
	bool HasWebView()
	{
		static const bool hasWebView = []() -> bool
		{
			auto getVersion = Find<HRESULT (STDAPICALLTYPE *)(LPCWSTR, LPWSTR *)>(
				"GetAvailableCoreWebView2BrowserVersionString");
			LPWSTR version = nullptr;
			const bool isThere = getVersion && SUCCEEDED(getVersion(nullptr, &version)) && version;
			if(isThere)
				Logger::Log("Battles use WebView2 " + Narrow(version) + ".", Logger::Level::INFO);
			else
				Logger::Log("There are no battles inside ships, because Microsoft Edge WebView2 is not installed.",
					Logger::Level::WARNING);
			CoTaskMemFree(version);
			return isThere;
		}();
		return hasWebView;
	}

	// The window that holds the page.
	HWND Holder()
	{
		return cover ? cover : window;
	}

	LRESULT CALLBACK OnCover(HWND handle, UINT message, WPARAM first, LPARAM second)
	{
		if(message == WM_SETFOCUS && controller)
		{
			controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
			return 0;
		}
		// Closing the battle means closing the game.
		if(message == WM_CLOSE)
		{
			PostMessageW(window, WM_CLOSE, 0, 0);
			return 0;
		}
		return DefWindowProcW(handle, message, first, second);
	}

	// The part of the screen that the game fills.
	bool Area(RECT &area)
	{
		POINT corner = {};
		if(!GetClientRect(window, &area) || area.right <= 0 || area.bottom <= 0 || !ClientToScreen(window, &corner))
			return false;
		OffsetRect(&area, corner.x, corner.y);
		return true;
	}

	void OpenCover()
	{
		RECT area;
		MONITORINFO monitor = {};
		monitor.cbSize = sizeof(monitor);
		if(cover || !Area(area) || !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)
				|| !EqualRect(&area, &monitor.rcMonitor))
			return;
		static const bool isKnown = []() -> bool
		{
			WNDCLASSEXW type = {};
			type.cbSize = sizeof(type);
			type.lpfnWndProc = OnCover;
			type.hInstance = GetModuleHandleW(nullptr);
			type.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
			type.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
			type.lpszClassName = L"EndlessBattle";
			return RegisterClassExW(&type);
		}();
		if(!isKnown)
			return;
		// The game owns it, so it always stays in front of the game, and is minimized together with it.
		cover = CreateWindowExW(0, L"EndlessBattle", L"Endless Sky", WS_POPUP | WS_CLIPCHILDREN,
			area.left, area.top, area.right - area.left, area.bottom - area.top, window, nullptr,
			GetModuleHandleW(nullptr), nullptr);
		if(!cover)
			return;
		Note("the game fills the screen, so the battle has its own window.");
		// Do not interrupt somebody who works on another screen.
		const bool isFront = GetForegroundWindow() == window;
		ShowWindow(cover, isFront ? SW_SHOW : SW_SHOWNOACTIVATE);
		if(isFront)
			SetForegroundWindow(cover);
	}

	// Hide the page, but keep it.
	void Park()
	{
		controller->put_IsVisible(FALSE);
		if(cover)
		{
			if(GetForegroundWindow() == cover)
				SetForegroundWindow(window);
			ShowWindow(cover, SW_HIDE);
		}
		if(window)
			SetFocus(window);
	}

	void Close()
	{
		++page;
		isParked = false;
		if(controller)
		{
			controller->Close();
			controller->Release();
			controller = nullptr;
		}
		if(cover)
		{
			if(GetForegroundWindow() == cover)
				SetForegroundWindow(window);
			DestroyWindow(cover);
			cover = nullptr;
		}
		// Now the keys belong to the game again.
		if(window)
			SetFocus(window);
	}

	void Fail(const string &why)
	{
		Logger::Log("The battle failed: " + why, Logger::Level::WARNING);
		if(!isRunning)
			return;
		Close();
		result = "result error\nwhy " + Quote(why) + "\n";
	}

	// Fill the window. The page was made for a tablet, so make it larger on a large screen.
	void Fit(bool isForced)
	{
		RECT now;
		if(cover && Area(now))
		{
			RECT old;
			if(GetWindowRect(cover, &old) && !EqualRect(&old, &now))
				SetWindowPos(cover, nullptr, now.left, now.top, now.right - now.left, now.bottom - now.top,
					SWP_NOZORDER | SWP_NOACTIVATE);
		}
		if(!controller || !GetClientRect(Holder(), &now))
			return;
		if(!isForced && EqualRect(&now, &bounds))
			return;
		// The window was minimized.
		if(now.right <= 0 || now.bottom <= 0)
			return;
		bounds = now;
		const HDC context = GetDC(Holder());
		const double scale = max(1., GetDeviceCaps(context, LOGPIXELSY) / 96.);
		ReleaseDC(Holder(), context);
		const double zoom = clamp(min(now.right / scale / 1360., now.bottom / scale / 820.), .6, 3.);
		controller->SetBoundsAndZoomFactor(now, zoom);
	}

	void Open();

	void OnMessage(const string &text)
	{
		if(text.empty())
			return;
		if(text[0] == 'r')
		{
			isReady = true;
			const auto time = chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now() - started);
			Logger::Log("The battle was ready after " + to_string(time.count()) + " seconds.", Logger::Level::INFO);
		}
		else if(text[0] == 's')
			save = text.substr(1);
		else if(text[0] == 'd')
			(received += text.substr(1)) += '\n';
		else if(text[0] == 'f' || text[0] == 'p')
		{
			isParked = text[0] == 'p';
			// The page cannot be closed while it is still talking. Poll does it.
			result = text.substr(1);
			if(result.empty())
				result = "result error\n";
			Logger::Log("The battle is over: " + result.substr(0, result.find('\n')), Logger::Level::INFO);
		}
	}

	// The page can ask for the same things as on Android.
	string Bridge()
	{
		string songs;
		for(const bool isLoud : {true, false})
		{
			const string name = isLoud ? "loud" : "stealth";
			if(Files::Exists(SongFolder() / (name + ".mp3")))
				songs += (songs.empty() ? "" : ",") + name + ":\"https://" + Narrow(SONG_HOST) + "/" + name + ".mp3\"";
		}
		return "(()=>{const p=t=>chrome.webview.postMessage(t);let s=" + Quote(save) + ";const r=" + Quote(request)
			+ ";window.ESDesktop=true;window.ESSongs={" + songs + "};window.ESDecks='https://" + Narrow(DECK_HOST)
			+ "/';window.ESGame={request:()=>r,ready:()=>p('r'),"
			"save:t=>{s=t||'';p('s'+s)},load:()=>s,finish:t=>p('f'+t),park:t=>p('p'+t),send:t=>p('d'+t),poll:()=>q.splice(0)};const q=[];"
			"chrome.webview.addEventListener('message',e=>{if(q.length<900)q.push(e.data)})})()";
	}

	void OnController(ICoreWebView2Controller *created)
	{
		Note("the page is there.");
		controller = created;
		controller->AddRef();
		Fit(true);
		Note("it fills the window.");

		ICoreWebView2 *view = nullptr;
		if(FAILED(controller->get_CoreWebView2(&view)) || !view)
		{
			Fail("the page has no view");
			return;
		}
		ICoreWebView2Settings *settings = nullptr;
		if(SUCCEEDED(view->get_Settings(&settings)) && settings)
		{
			settings->put_AreDefaultContextMenusEnabled(FALSE);
			settings->put_AreDefaultScriptDialogsEnabled(FALSE);
			settings->put_AreDevToolsEnabled(FALSE);
			settings->put_IsStatusBarEnabled(FALSE);
			settings->put_IsZoomControlEnabled(FALSE);
			// Keys like F5 must not reload the battle.
			Settings3 *more = nullptr;
			if(SUCCEEDED(settings->QueryInterface(IID_SETTINGS_3, reinterpret_cast<void **>(&more))) && more)
			{
				more->SetBrowserKeys(FALSE);
				more->Release();
			}
			settings->Release();
		}
		WebView3 *folders = nullptr;
		HRESULT code = view->QueryInterface(IID_WEBVIEW_3, reinterpret_cast<void **>(&folders));
		if(SUCCEEDED(code) && folders)
		{
			code = folders->MapFolder(BATTLE_HOST.c_str(), filesystem::absolute(BattleFolder()).make_preferred().c_str(), 1);
			error_code error;
			filesystem::create_directories(SongFolder(), error);
			folders->MapFolder(SONG_HOST.c_str(), filesystem::absolute(SongFolder()).make_preferred().c_str(), 1);
			filesystem::create_directories(ShipDecks::Folder(), error);
			folders->MapFolder(DECK_HOST.c_str(),
				filesystem::absolute(ShipDecks::Folder()).make_preferred().c_str(), 1);
			folders->Release();
		}
		if(FAILED(code))
		{
			view->Release();
			Fail("WebView2 is too old, " + Code(code));
			return;
		}
		Note("the folders are open.");
		// An update of the game must not show old files.
		view->CallDevToolsProtocolMethod(L"Network.enable", L"{}", nullptr);
		view->CallDevToolsProtocolMethod(L"Network.setCacheDisabled", L"{\"cacheDisabled\":true}", nullptr);

		Note("the cache is off.");
		EventRegistrationToken token;
		auto *onMessage = new MessageHandler([](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *arguments)
		{
			LPWSTR text = nullptr;
			if(SUCCEEDED(arguments->TryGetWebMessageAsString(&text)) && text)
				OnMessage(Narrow(text));
			CoTaskMemFree(text);
		});
		view->add_WebMessageReceived(onMessage, &token);
		onMessage->Release();
		auto *onFailed = new FailedHandler([](ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *arguments)
		{
			COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED;
			arguments->get_ProcessFailedKind(&kind);
			Logger::Log("A process of the battle stopped, kind " + to_string(kind) + ".", Logger::Level::WARNING);
			// Other processes, like the one that draws, start again on their own.
			if(kind <= COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE)
				crashes |= kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_UNRESPONSIVE ? 0 : 0x100;
		});
		view->add_ProcessFailed(onFailed, &token);
		onFailed->Release();
		// Links in the credits open in the browser.
		auto *onNewWindow = new NewWindowHandler([](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *arguments)
		{
			arguments->put_Handled(TRUE);
			LPWSTR address = nullptr;
			if(SUCCEEDED(arguments->get_Uri(&address)) && address && !wstring(address).rfind(L"https://", 0))
				ShellExecuteW(nullptr, L"open", address, nullptr, nullptr, SW_SHOWNORMAL);
			CoTaskMemFree(address);
		});
		view->add_NewWindowRequested(onNewWindow, &token);
		onNewWindow->Release();

		Note("the page can talk to the game.");
		const int current = page;
		view->AddRef();
		auto *onScript = new ScriptHandler([view, current](HRESULT code, LPCWSTR)
		{
			if(current == page)
			{
				if(SUCCEEDED(code))
					code = view->Navigate((L"https://" + BATTLE_HOST + L"/index.html").c_str());
				Note("loading.");
				if(FAILED(code))
					Fail("the page did not load, " + Code(code));
				else if(controller)
					controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
			}
			view->Release();
		});
		view->AddScriptToExecuteOnDocumentCreated(Wide(Bridge()).c_str(), onScript);
		onScript->Release();
		view->Release();
	}

	void OpenPage()
	{
		const int current = page;
		auto *onController = new ControllerHandler([current](HRESULT code, ICoreWebView2Controller *created)
		{
			if(current != page || !isRunning)
			{
				if(created)
					created->Close();
			}
			else if(FAILED(code) || !created)
				Fail("WebView2 did not open, " + Code(code));
			else
				OnController(created);
		});
		Note("WebView2 has started.");
		const HRESULT code = environment->CreateCoreWebView2Controller(Holder(), onController);
		onController->Release();
		if(FAILED(code))
			Fail("WebView2 did not open, " + Code(code));
	}

	void Open()
	{
		++page;
		isReady = false;
		started = chrono::steady_clock::now();
		OpenCover();
		if(environment)
		{
			OpenPage();
			return;
		}
		auto create = Find<HRESULT (STDAPICALLTYPE *)(LPCWSTR, LPCWSTR, ICoreWebView2EnvironmentOptions *,
			ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *)>("CreateCoreWebView2EnvironmentWithOptions");
		if(!create)
		{
			Fail("WebView2 is missing");
			return;
		}
		// Voices and music start on their own, and laptops use their faster graphics card.
		SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
			L"--autoplay-policy=no-user-gesture-required --force_high_performance_gpu");
		// SDL usually did this already.
		CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		const int current = page;
		auto *onEnvironment = new EnvironmentHandler([current](HRESULT code, ICoreWebView2Environment *created)
		{
			if(SUCCEEDED(code) && created && !environment)
			{
				environment = created;
				environment->AddRef();
			}
			if(current != page || !isRunning)
				return;
			if(!environment)
				Fail("WebView2 did not start, " + Code(code));
			else
				OpenPage();
		});
		Note("starting WebView2.");
		const filesystem::path folder = Files::Config() / "battle";
		const HRESULT code = create(nullptr, filesystem::absolute(folder).make_preferred().c_str(), nullptr, onEnvironment);
		onEnvironment->Release();
		if(FAILED(code))
			Fail("WebView2 did not start, " + Code(code));
	}

	// The name of the song is kept in a file next to it.
	filesystem::path SongName(bool isLoud)
	{
		return SongFolder() / (isLoud ? "loud.txt" : "stealth.txt");
	}
}



bool WinBattle::HasShip(const string &model)
{
	static const set<string> ships = []()
	{
		set<string> ships;
		const string text = Files::Read(BattleFolder() / "ships.txt");
		for(size_t start = 0; start < text.size(); )
		{
			size_t end = min(text.find('\n', start), text.size());
			const size_t next = end + 1;
			while(end > start && text[end - 1] == '\r')
				--end;
			if(end > start)
				ships.insert(text.substr(start, end - start));
			start = next;
		}
		return ships;
	}();
	return ships.contains(model) && HasWebView();
}



void WinBattle::Start(const string &text)
{
	// The battle covers the window of the game, which belongs to this thread.
	if(!window)
	{
		EnumThreadWindows(GetCurrentThreadId(), [](HWND handle, LPARAM) -> BOOL
		{
			wchar_t name[32] = {};
			GetClassNameW(handle, name, 32);
			if(!IsWindowVisible(handle) || wstring(name).rfind(L"SDL_app", 0))
				return TRUE;
			window = handle;
			return FALSE;
		}, 0);
	}
	Close();
	request = text;
	result.clear();
	save.clear();
	received.clear();
	crashes = 0;
	isRunning = true;
	if(!window)
		Fail("there is no window");
	else
		Open();
}



string WinBattle::Poll()
{
	if(!isRunning)
		return {};
	if(!result.empty())
	{
		if(isParked && controller)
			Park();
		else
			Close();
		isRunning = false;
		string done;
		swap(done, result);
		return done;
	}
	// The page crashed or ran out of memory. Open it again, and it goes on from the last checkpoint.
	if(crashes & 0x100)
	{
		crashes = (crashes & 0xff) + 1;
		Close();
		if(environment)
		{
			environment->Release();
			environment = nullptr;
		}
		if(crashes > 2)
			Fail("it crashed");
		else
			Open();
		return {};
	}
	if(!isReady && chrono::steady_clock::now() - started > PATIENCE)
		Fail("it did not get ready");
	Fit(false);
	// After a click on the title bar or a switch between windows, the keys go back to the battle.
	if(cover && GetForegroundWindow() == window)
		SetForegroundWindow(cover);
	if(controller && GetForegroundWindow() == Holder() && GetFocus() == Holder())
		controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
	return {};
}



void WinBattle::Send(const string &text)
{
	ICoreWebView2 *view = nullptr;
	if(!isRunning || !isReady || !controller || FAILED(controller->get_CoreWebView2(&view)) || !view)
		return;
	view->PostWebMessageAsString(Wide(text).c_str());
	view->Release();
}



string WinBattle::Receive()
{
	string text;
	swap(text, received);
	return text;
}



bool WinBattle::IsParked()
{
	return isParked && !isRunning && controller;
}



bool WinBattle::Unpark(const string &text)
{
	// It may have crashed while nobody looked at it.
	if(!IsParked() || (crashes & 0x100))
		return false;
	isParked = false;
	request = text;
	result.clear();
	save.clear();
	received.clear();
	crashes = 0;
	isRunning = true;
	// The game may fill the screen now, or not anymore.
	if(cover)
	{
		ShowWindow(cover, SW_SHOW);
		if(GetForegroundWindow() == window)
			SetForegroundWindow(cover);
	}
	else
	{
		OpenCover();
		if(cover)
			controller->put_ParentWindow(cover);
	}
	controller->put_IsVisible(TRUE);
	Fit(true);
	controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
	return true;
}



void WinBattle::Cancel()
{
	if(!isRunning && !isParked)
		return;
	Close();
	isRunning = false;
	result.clear();
}



string WinBattle::Song(bool isLoud)
{
	const filesystem::path name = SongName(isLoud);
	return Files::Exists(name) ? Files::Read(name) : string{};
}



void WinBattle::SetSong(bool isLoud, bool isRemoved)
{
	const filesystem::path song = SongFolder() / (isLoud ? "loud.mp3" : "stealth.mp3");
	error_code error;
	if(isRemoved)
	{
		filesystem::remove(song, error);
		filesystem::remove(SongName(isLoud), error);
		return;
	}
	wchar_t path[1024] = {};
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof(dialog);
	dialog.hwndOwner = GetActiveWindow();
	dialog.lpstrFilter = L"Songs\0*.mp3;*.m4a;*.aac;*.ogg;*.opus;*.flac;*.wav\0All files\0*.*\0";
	dialog.lpstrFile = path;
	dialog.nMaxFile = 1024;
	dialog.lpstrTitle = isLoud ? L"Loud music" : L"Stealth music";
	// Without this the game would no longer find its own files.
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
	if(!GetOpenFileNameW(&dialog))
		return;
	// Copy the song, so that it is still there if the original is moved or deleted.
	filesystem::create_directories(SongFolder(), error);
	if(!CopyFileW(path, song.c_str(), FALSE))
	{
		Logger::Log("The song could not be copied.", Logger::Level::WARNING);
		return;
	}
	Files::Write(SongName(isLoud), Narrow(filesystem::path(path).stem().wstring()));
}
