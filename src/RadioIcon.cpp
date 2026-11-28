#include "RadioIcon.h"
#include "Logger.h"
#include "RadioDialog.h"
#include "Localization.h"

#include "cGZMessage.h"
#include "cGZPersistResourceKey.h"
#include "cIGZWin.h"
#include "cIGZWinBtn.h"
#include "cIGZWinGen.h"
#include "cIGZWinMgr.h"
#include "cISC4App.h"
#include "cRZAutoRefCount.h"
#include "cRZBaseString.h"
#include "cRZBaseWinProc.h"
#include "GZServPtrs.h"
#include "SC4UI.h"

namespace
{
	// ui/RadioIcon.ui in SC4RadioStation.dat
	constexpr uint32_t kUIType = 0x00000000;
	constexpr uint32_t kUIGroup = 0x96A006B0;
	constexpr uint32_t kUIInstance = 0x5AD10C70;
	constexpr uint32_t kContainerID = 0x5AD10C70;
	constexpr uint32_t kButtonID = 0x5AD10C71;

	class IconWinProc : public cRZBaseWinProc
	{
	public:
		bool DoWinProcMessage(cIGZWin* pWin, cGZMessage& msg) override
		{
			if (msg.dwMessageType == cIGZWin::tWinProcMessageTypes::Command &&
				msg.dwData1 == cIGZWinBtn::tBtnWinProcCommands::Activated &&
				msg.dwData2 == kButtonID) {
				RadioDialog::Show();
				return true;
			}
			return false;
		}
	};

	RadioIcon::Placement g_placement;
	cRZAutoRefCount<cIGZWinGen> g_container;
	cRZAutoRefCount<cIGZWinProc> g_winProc;

	cIGZWin* MainWindow()
	{
		cISC4AppPtr app;
		return app ? app->GetMainWindow() : nullptr;
	}

	bool IsAlive(cIGZWinMgr* winMgr)
	{
		return g_container && winMgr && winMgr->IsWindowValid(g_container->AsIGZWin());
	}

	bool Create(cIGZWin* parent)
	{
		cRZAutoRefCount<cIGZWinGen> container;
		if (!SC4UI::CreateWindowFromScript(cGZPersistResourceKey(kUIType, kUIGroup, kUIInstance), parent,
			kContainerID, GZIID_cIGZWinGen, container.AsPPVoid())) {
			Logger::Write("Cannot create the radio button: is SC4RadioStation.dat in the Plugins folder?");
			return false;
		}
		if (!g_winProc) {
			g_winProc = new IconWinProc();
		}
		container->SetWinProc(g_winProc);
		g_container = container;

		// Tooltip in the game's language ("Title|Description", like the toolbar buttons).
		cRZAutoRefCount<cIGZWinBtn> button;
		if (container->AsIGZWin()->GetChildAsRecursive(kButtonID, GZIID_cIGZWinBtn, button.AsPPVoid())) {
			button->SetTipText(cRZBaseString(Localization::Get(Localization::Text::IconTooltip).c_str()));
		}
		return true;
	}

	void Place(cIGZWin* parent)
	{
		cIGZWin* win = g_container->AsIGZWin();
		const int32_t x = g_placement.x >= 0 ? g_placement.x : parent->GetW() - win->GetW() + g_placement.x;
		const int32_t y = g_placement.y >= 0 ? g_placement.y : parent->GetH() - win->GetH() + g_placement.y;
		win->GZWinMoveTo(x, y);
		win->PullToFront();
	}
}

void RadioIcon::Init(const Placement& placement)
{
	g_placement = placement;
}

void RadioIcon::Refresh()
{
	if (!g_placement.visible) return;

	cIGZWin* parent = MainWindow();
	cIGZWinMgrPtr winMgr;
	if (!parent || !winMgr) return;

	if (!IsAlive(winMgr)) {
		g_container.Reset();
		if (!Create(parent)) return;
	}
	Place(parent);
}

void RadioIcon::Shutdown()
{
	cIGZWinMgrPtr winMgr;
	if (IsAlive(winMgr)) g_container->SetWinProc(nullptr);
	g_container.Reset();
	g_winProc.Reset();
}
