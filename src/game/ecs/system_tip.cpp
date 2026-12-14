#include "system_tip.h"

#include "game/ui/form_main.h"
#include "ui/gui_manager.h"
#include "game/game_config.h"

namespace game
{
	DeclareEcsSystem(TipSystem, EcsPriority::Low);

	TipSystem::TipSystem(GameContext& context) : EcsSystem(context)
	{
		_context.dispatcher().sink<EvtSystemTip>().connect<&TipSystem::onSystemTip>(this);
	}

	TipSystem::~TipSystem()
	{
	}

	void TipSystem::update(float delta)
	{
		_remainMs -= (int)_context.frameTicker().deltaMs();
		if (_remainMs > 0)
		{
			return;
		}

		setTipVisible(false);
	}

	void TipSystem::onSystemTip(const EvtSystemTip& e)
	{
		auto label = tipLabel();
		if (!label)
		{
			return;
		}

		label->setText(e.tip);
		label->setVisible(true);

		_remainMs = _context.gameConfig().tip.duration;
	}

	void TipSystem::setTipVisible(bool visible)
	{
		auto label = tipLabel();
		if (label)
		{
			label->setVisible(visible);
		}
	}

	ui::Label* TipSystem::tipLabel()
	{
		auto* form = ui::GuiManager::inst().getForm<FormMain>("form_main");
		return form ? form->systemTipLabel() : nullptr;
	}
}
