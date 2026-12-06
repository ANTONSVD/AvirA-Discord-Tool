#pragma once
#include "AvirA.hpp"
#include "imgui.h"

namespace AvirA
{
	extern ImFont* g_font_title;
	extern ImFont* g_font_section;
	extern ImFont* g_font_small;
	extern ImFont* g_font_mono;
	extern ImTextureID g_logo_texture;

	class C_Theme
	{
	public:
		static void Apply();
		static void Spinner(const char* id, float size, float thickness);
		static bool FadedButton(const char* id, const char* label, bool active, float width = 0);
		static float Pulse(u64 millis, float speed = 1.0f);
		static unsigned BarColor(float fraction);

		static unsigned AccentU32(float alpha = 1.0f);
		static ImVec2 AccentVec(float alpha = 1.0f);

		static void PageTitle(const char* title, const char* subtitle);
		static void SectionHeader(const char* title, const char* subtitle = nullptr);
		static void Help(const char* tip);
		static bool Switch(const char* id, bool* value);
		static bool Toggle(const char* label, bool* value);
		static bool Check(const char* label, bool* value);
		static bool SliderInt(const char* label, int* value, int min, int max);
		static bool NavItem(const char* id, const char* icon, const char* label, const char* badge, bool active, int indent);
		static void Backdrop();
		static void StatusChip(float x, float y, const char* text, float r, float g, float b, bool pulse);
		static bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
		static void Chip(const char* text, float r, float g, float b);
		static void ChipAccent(const char* text);
		static void Divider();
		static void Card(const char* id, float height, const char* title, const char* tip, const char* subtitle = nullptr);
		static void CardEnd();
		static void EmptyState(const char* text);

		static float m_accent_r;
		static float m_accent_g;
		static float m_accent_b;
	};
}