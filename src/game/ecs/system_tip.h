#pragma once


#include "game/ecs/system_utils.h"

namespace ui
{
	class Label;
}

namespace game
{
	// 系统提示：响应 EvtSystemTip，在 FormMain 的 txt_system_tip 上显示文字，到时自动隐藏
	class TipSystem : public EcsSystem
	{
	public:
		TipSystem(GameContext& context);
		~TipSystem() override;

		void update(float delta) override;

	private:
		void onSystemTip(const EvtSystemTip& e);

		void setTipVisible(bool visible);

		ui::Label* tipLabel();

	private:
		int _remainMs = 0;
	};
}
