#include "App.hpp"
#include "Theme.hpp"
#include <Windows.h>
#include <d3d11.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace AvirA
{
	struct S_Frame
	{
		HWND m_window = nullptr;
		WNDCLASSEXW m_class = {};
		ID3D11Device* m_device = nullptr;
		ID3D11DeviceContext* m_context = nullptr;
		IDXGISwapChain* m_swap = nullptr;
		ID3D11RenderTargetView* m_target = nullptr;
		C_App m_app;
		bool m_done = false;
	};

	static S_Frame m_frame;

	static bool CreateDevice(HWND window)
	{
		DXGI_SWAP_CHAIN_DESC desc = {};
		desc.BufferCount = 2;
		desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.BufferDesc.RefreshRate.Numerator = 60;
		desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		desc.OutputWindow = window;
		desc.SampleDesc.Count = 1;
		desc.Windowed = TRUE;
		desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
		UINT flags = 0;
		D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
		D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;
		HRESULT d3d_hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, &level, 1, D3D11_SDK_VERSION, &desc, &m_frame.m_swap, &m_frame.m_device, &got, &m_frame.m_context);
		if (d3d_hr != S_OK)
		{
			FILE* lg = nullptr;
			fopen_s(&lg, "d3dfail.txt", "wb");
			if (lg)
			{
				char buf[128];
				sprintf_s(buf, sizeof(buf), "d3d hr=0x%08lx", (unsigned long)d3d_hr);
				std::fwrite(buf, 1, strlen(buf), lg);
				std::fclose(lg);
			}
			return false;
		}
		ID3D11Texture2D* back = nullptr;
		m_frame.m_swap->GetBuffer(0, IID_PPV_ARGS(&back));
		if (back)
		{
			m_frame.m_device->CreateRenderTargetView(back, nullptr, &m_frame.m_target);
			back->Release();
		}
		return m_frame.m_target != nullptr;
	}

	static void CleanupDevice()
	{
		if (m_frame.m_target)
		{
			m_frame.m_target->Release();
			m_frame.m_target = nullptr;
		}
		if (m_frame.m_swap)
		{
			m_frame.m_swap->Release();
			m_frame.m_swap = nullptr;
		}
		if (m_frame.m_context)
		{
			m_frame.m_context->Release();
			m_frame.m_context = nullptr;
		}
		if (m_frame.m_device)
		{
			m_frame.m_device->Release();
			m_frame.m_device = nullptr;
		}
	}

	static LRESULT WINAPI WindowProc(HWND window, UINT message, WPARAM width, LPARAM height)
	{
		if (::ImGui_ImplWin32_WndProcHandler(window, message, width, height))
			return true;
		if (message == WM_SIZE && width != SIZE_MINIMIZED && m_frame.m_device)
		{
			if (m_frame.m_target)
			{
				m_frame.m_target->Release();
				m_frame.m_target = nullptr;
			}
			m_frame.m_swap->ResizeBuffers(0, (UINT)LOWORD(height), (UINT)HIWORD(height), DXGI_FORMAT_UNKNOWN, 0);
			ID3D11Texture2D* back = nullptr;
			m_frame.m_swap->GetBuffer(0, IID_PPV_ARGS(&back));
			if (back)
			{
				m_frame.m_device->CreateRenderTargetView(back, nullptr, &m_frame.m_target);
				back->Release();
			}
			return 0;
		}
		if (message == WM_SYSCOMMAND && (width & 0xFFF0) == SC_KEYMENU)
			return 0;
		if (message == WM_DESTROY)
		{
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(window, message, width, height);
	}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmd, int show)
{
	using namespace AvirA;
	(void)prev;
	(void)cmd;
	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.style = CS_CLASSDC;
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = instance;
	wc.lpszClassName = L"AvirA Discord Tool";
	SetLastError(0);
	RegisterClassExW(&wc);
	DWORD reg_err = GetLastError();
	HWND window = CreateWindowExW(0, wc.lpszClassName, L"AvirA Discord Tool", WS_POPUP | WS_VISIBLE | WS_SYSMENU | WS_MINIMIZEBOX, 60, 40, 1020, 680, nullptr, nullptr, wc.hInstance, nullptr);
	DWORD cw_err = GetLastError();
	{
	}
	HICON big_icon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 64, 64, LR_DEFAULTCOLOR);
	HICON small_icon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
	if (big_icon)
		SendMessageW(window, WM_SETICON, ICON_BIG, (LPARAM)big_icon);
	if (small_icon)
		SendMessageW(window, WM_SETICON, ICON_SMALL, (LPARAM)small_icon);
	if (!CreateDevice(window))
	{
		CleanupDevice();
		UnregisterClassW(wc.lpszClassName, wc.hInstance);
		return 1;
	}
	ShowWindow(window, show);
	UpdateWindow(window);
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	static const ImWchar full_ranges[] = {
		0x0020, 0x00FF,
		0x0400, 0x04FF,
		0x2000, 0x206F,
		0x20A0, 0x20CF,
		0x2100, 0x214F,
		0x2190, 0x21FF,
		0x2200, 0x22FF,
		0x2300, 0x23FF,
		0x2460, 0x24FF,
		0x2500, 0x25FF,
		0x2600, 0x27BF,
		0x2B00, 0x2BFF,
		0xFE00, 0xFE0F,
		0x1F000, 0x1FAFF,
		0xE0020, 0xE007F,
		0
	};
	static const ImWchar emoji_only[] = {
		0x200D, 0x200D,
		0x20D0, 0x20FF,
		0x2100, 0x214F,
		0x2190, 0x21FF,
		0x2300, 0x23FF,
		0x2460, 0x24FF,
		0x25A0, 0x25FF,
		0x2600, 0x27BF,
		0x2B00, 0x2BFF,
		0xFE00, 0xFE0F,
		0x1F000, 0x1FAFF,
		0xE0020, 0xE007F,
		0
	};
	ImFontConfig base_cfg;
	base_cfg.OversampleH = 2;
	base_cfg.OversampleV = 2;
	base_cfg.PixelSnapH = true;
	ImFont* body = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 15.0f, &base_cfg, full_ranges);
	if (!body)
		body = io.Fonts->AddFontDefault();
	{
		ImFontConfig merge;
		merge.MergeMode = true;
		merge.PixelSnapH = true;
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisym.ttf", 15.0f, &merge, emoji_only);
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguiemj.ttf", 15.0f, &merge, emoji_only);
	}
	{
		ImFontConfig cfg = base_cfg;
		g_font_title = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", 18.0f, &cfg, full_ranges);
	}
	{
		ImFontConfig cfg = base_cfg;
		g_font_small = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 12.5f, &cfg, full_ranges);
	}
	{
		ImFontConfig cfg = base_cfg;
		g_font_mono = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", 13.0f, &cfg, full_ranges);
	}
	if (!g_font_title)
		g_font_title = body;
	if (!g_font_small)
		g_font_small = body;
	if (!g_font_mono)
		g_font_mono = body;
	C_Theme::Apply();
	ImGui_ImplWin32_Init(window);
	ImGui_ImplDX11_Init(m_frame.m_device, m_frame.m_context);
	m_frame.m_app.Initialize();
	MSG msg = {};
	while (msg.message != WM_QUIT && !m_frame.m_done)
	{
		if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			continue;
		}
		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();
		m_frame.m_app.Draw();
		ImGui::Render();
		ImVec4 clear = ImVec4(0.05f, 0.05f, 0.055f, 1.0f);
		m_frame.m_context->OMSetRenderTargets(1, &m_frame.m_target, nullptr);
		m_frame.m_context->ClearRenderTargetView(m_frame.m_target, (float*)&clear);
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
		m_frame.m_swap->Present(1, 0);
		static bool shot_was = false;
		bool shot_now = GetFileAttributesA("shot_now") != INVALID_FILE_ATTRIBUTES;
		if (shot_now && !shot_was)
		{
			RECT wr;
			GetWindowRect(window, &wr);
			int w = wr.right - wr.left;
			int h = wr.bottom - wr.top;
			HDC wdc = GetDC(window);
			HDC mdc = CreateCompatibleDC(wdc);
			HBITMAP bm = CreateCompatibleBitmap(wdc, w, h);
			HGDIOBJ old = SelectObject(mdc, bm);
			PrintWindow(window, mdc, 2);
			BITMAPINFO bi = {};
			bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bi.bmiHeader.biWidth = w;
			bi.bmiHeader.biHeight = -h;
			bi.bmiHeader.biPlanes = 1;
			bi.bmiHeader.biBitCount = 32;
			bi.bmiHeader.biCompression = BI_RGB;
			std::vector<unsigned char> px((size_t)w * h * 4);
			GetDIBits(mdc, bm, 0, h, &px[0], &bi, DIB_RGB_COLORS);
			FILE* f = nullptr;
			fopen_s(&f, "shot.bmp", "wb");
			if (f)
			{
				BITMAPFILEHEADER fh = {};
				fh.bfType = 0x4D42;
				fh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
				fh.bfSize = fh.bfOffBits + (DWORD)px.size();
				std::fwrite(&fh, sizeof(fh), 1, f);
				std::fwrite(&bi.bmiHeader, sizeof(BITMAPINFOHEADER), 1, f);
				std::fwrite(px.data(), 1, px.size(), f);
				std::fclose(f);
			}
			SelectObject(mdc, old);
			DeleteObject(bm);
			DeleteDC(mdc);
			ReleaseDC(window, wdc);
			DeleteFileA("shot_now");
		}
		shot_was = shot_now;
	}
	m_frame.m_app.Shutdown();
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	CleanupDevice();
	DestroyWindow(window);
	UnregisterClassW(wc.lpszClassName, wc.hInstance);
	return 0;
}
