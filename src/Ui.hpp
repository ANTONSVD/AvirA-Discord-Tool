#pragma once
#include "imgui.h"

namespace AvirA
{
	namespace Ui
	{
		inline const ImU32 Bg = IM_COL32(12, 13, 15, 255);
		inline const ImU32 Chrome = IM_COL32(15, 16, 19, 255);
		inline const ImU32 Sidebar = IM_COL32(16, 17, 20, 255);
		inline const ImU32 Panel = IM_COL32(20, 22, 26, 255);
		inline const ImU32 Panel2 = IM_COL32(23, 25, 30, 255);
		inline const ImU32 Panel3 = IM_COL32(28, 31, 36, 255);
		inline const ImU32 Popup = IM_COL32(22, 24, 29, 255);
		inline const ImU32 Line = IM_COL32(38, 42, 48, 255);
		inline const ImU32 LineStrong = IM_COL32(52, 57, 64, 255);
		inline const ImU32 Text = IM_COL32(230, 232, 235, 255);
		inline const ImU32 Text2 = IM_COL32(163, 169, 178, 255);
		inline const ImU32 Text3 = IM_COL32(111, 118, 128, 255);
		inline const ImU32 Accent = IM_COL32(224, 160, 75, 255);
		inline const ImU32 Accent2 = IM_COL32(240, 182, 100, 255);
		inline const ImU32 AccentDark = IM_COL32(27, 18, 5, 255);
		inline const ImU32 AccentBg = IM_COL32(36, 29, 19, 255);
		inline const ImU32 Green = IM_COL32(111, 207, 151, 255);
		inline const ImU32 GreenBg = IM_COL32(21, 33, 26, 255);
		inline const ImU32 Red = IM_COL32(223, 115, 124, 255);
		inline const ImU32 RedBg = IM_COL32(38, 23, 25, 255);
		inline const ImU32 Blue = IM_COL32(127, 166, 216, 255);
		inline const ImU32 BlueBg = IM_COL32(22, 28, 37, 255);

		enum EButton
		{
			ButtonNormal = 0,
			ButtonPrimary,
			ButtonDanger,
			ButtonQuiet,
			ButtonSubtle
		};

		enum EPill
		{
			PillNeutral = 0,
			PillGreen,
			PillAmber,
			PillRed,
			PillBlue
		};

		enum EIcon
		{
			IconGrid = 0,
			IconRadar,
			IconCrosshair,
			IconSend,
			IconChat,
			IconKeyboard,
			IconWebhook,
			IconBroom,
			IconShield,
			IconBolt,
			IconVolume,
			IconServer,
			IconSliders,
			IconSearch,
			IconPlus,
			IconRefresh,
			IconChevronDown,
			IconChevronRight,
			IconEye,
			IconEyeOff,
			IconX,
			IconCheck,
			IconCopy,
			IconKey,
			IconInfo,
			IconFilter,
			IconPlay,
			IconStop,
			IconMic,
			IconDownload,
			IconUpload,
			IconClock,
			IconUser,
			IconTrash,
			IconExternal,
			IconTerminal,
			IconDots,
			IconArrowRight,
			IconWarning,
			IconSpark
		};

		void Icon(ImDrawList* draw, int kind, ImVec2 pos, float size, ImU32 color, float thickness = 1.6f);
		bool Button(const char* label, float width = 0, int kind = ButtonNormal, float height = 28, bool disabled = false);
		bool IconButton(const char* id, int icon, float size = 28, float icon_size = 14, const char* tip = nullptr);
		void Pill(const char* text, int kind = PillNeutral);
		void Dot(ImVec2 pos, ImU32 color, float radius = 3.0f);
		bool Switch(const char* id, bool* value);
		bool Check(const char* label, bool* value);
		bool ToggleRow(const char* id, const char* title, const char* help, bool* value);
		void Label(const char* text);
		void Muted(const char* text);
		void Tiny(const char* text);
		void Mono(const char* text, ImU32 color = Text2);
		void MonoAt(ImVec2 pos, const char* text, ImU32 color = Text2);
		bool TabBar(const char* id, const char* const* labels, int count, int* active);
		bool BeginCard(const char* id, float height = 0.0f, bool pad = true);
		void EndCard();
		void CardHeader(const char* title, const char* desc = nullptr);
		void CardHeaderEnd();
		void Divider();
		void Progress(float fraction, ImVec2 size);
		void FieldLabel(const char* text);
		void HelpText(const char* text);
		void SeparatorText(const char* text);
		void IconText(int icon, const char* text, ImU32 color = Text2);
		void Spinner(ImVec2 pos, float radius, ImU32 color = Accent);
		void Tooltip(const char* text);
		bool InputText(const char* id, char* buffer, size_t size, const char* hint, float width = 0, bool mono = false, bool read_only = false);
		bool Password(const char* id, char* buffer, size_t size, const char* hint, bool* visible, float width = 0);
		bool Combo(const char* id, int* index, const char* const* items, int count, float width = 0);
		void KeyValue(const char* key, const char* value, bool mono_value = false);
		void Empty(const char* title, const char* text);
		void Callout(const char* text, bool red = false);
		void Banner(const char* title, const char* text, bool red = true);
		void ToolbarGap(float px = 6.0f);
		void PushTableStyle();
		void PopTableStyle();
	}
}