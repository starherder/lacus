#include "imform_debug.h"
#include "spdlog/spdlog.h"
#include "game/scene/game_scene.h"
#include "game/scene/game_context.h"
#include "game/scene/game_data.h"
#include "game/scene/object_manager.h"
#include "game/logic/game_play.h"
#include "game/logic/game_logic.h"
#include "game/ecs/comp_fight.h"
#include "game/scene/game_context.h"

#include "ui/gui_manager.h"
#include "samples/sample_plugin_manager.h"

#include "game/ui/ui_logic_events.h"
#include "utility/translator.h"

#include "game/logic/game_play_auto_chess.h"
#include "game/logic_config.h"
#include "effect/effect_manager.h"
#include "game/ecs/comm_event.h"
#include "game/scene/story_manager.h"


namespace game 
{

ImFormDebug::ImFormDebug()
{
}

ImFormDebug::~ImFormDebug()
{
}

void ImFormDebug::init(GameContext* context)
{
    _context = context;

    auto& particles = particle::ParticleManager::inst().getAllParticleConfigs();
    for (auto& [name, file] : particles) 
    {
        _particleNames.push_back(name.c_str());
    }

    _emotionNames = _context->logicConfig().getAllEmotionNames();

    _context->eventDispatcher().onMouseLeftClicked.connect(this, &ImFormDebug::onMouseLeftClick, -1);
}

void ImFormDebug::showGridInfo(const Vec2i& grid, const std::set<entt::entity>& objs)
{
    _curGridInfo = {grid, objs};
}
    
void ImFormDebug::onMouseLeftClick(const Vec2& pos)
{
    if (_debugMode == DebugMode::PutObject)
    {
        auto scenePos = _context->camera().screenToWorld(pos);
        scenePos = _context->scene().normalToGridPos(scenePos);
        _context->scene().createObjectInScene(_selectCfgId, scenePos, _campSide);
    }
}

void ImFormDebug::draw()
{
    _selectEntity = _context->gamePlay().getSelectEntity();
    //_selectEntity = _context->scene().getSelectEntity();

    ImGui::Begin("debug");
    {
        drawSceneInfo();
        
        ImGui::Separator();

        static bool show_mainform = true;
        if (ImGui::Checkbox("mainform##debug", &show_mainform))
        {
            _context->gameLogic().showMainForm(show_mainform);
        }

        ImGui::SameLine();

        static bool show_debug = false;
        if(ImGui::Checkbox("show debug", &show_debug))
        {
            _context->scene().setDebugInfo(show_debug);
        }

        ImGui::SameLine();

        static bool show_hud = false;
        if (ImGui::Checkbox("show HUD", &show_hud))
        {
            auto form = imgui::ImFormManager::inst().getForm<samples::ImGuiFormHUD>("ImGuiFormHUD");
            if (form) {
                form->show(show_hud);
            }
        }

        ImGui::SameLine();

        static bool drag_object = false;
        if (ImGui::Checkbox("drag object", &drag_object))
        {
            //_context->scene().setObjectDragable(drag_object);
        }

        ImGui::SameLine();

        static bool camera_drag = false;
        if (ImGui::Checkbox("camera_drag", &camera_drag))
        {
            _context->scene().camera().setDragMode(camera_drag);
        }

        static bool camera_move = false;
        if (ImGui::Checkbox("camera_move", &camera_move))
        {
            _context->scene().camera().setMoveByKey(camera_move);
        }

        static bool camera_limit = false;
        if (ImGui::Checkbox("camera_limit", &camera_limit))
        {
            Rect area = {_context->scene().scenePos(), _context->scene().sceneSize()  };
            _context->scene().camera().setLimitArea(camera_limit, area);
        }

        ImGui::Separator();

        if (ImGui::Button("sky")) 
        {
            _showSkyWindow = !_showSkyWindow;
        }

        ImGui::SameLine(0, 20);

        if (ImGui::Button("camera")) {
            _showCameraWindow = !_showCameraWindow;
        }

        ImGui::SameLine(0, 20);

        if (ImGui::Button("story")) 
        {
            _showStoryWindow = !_showStoryWindow;
        }

        ImGui::SameLine(0, 20);

        if (ImGui::Button("effect")) 
        {
            _showEffectWindow = !_showEffectWindow;
        }

        ImGui::SameLine(0, 20);

        if (ImGui::Button("reload UI"))
        {
            ui::GuiManager::inst().reloadForms();
        }

        if (ImGui::Button("reload resource"))
        {
            on_reload_res.emit();
        }

        ImGui::SameLine(0, 20);

        if (ImGui::Button("reload script"))
        {
            on_reload_script.emit();
        }

        ImGui::Separator();

        ImGui::Text("input");

        ImGui::SameLine();
        if (ImGui::RadioButton("null##input", _debugMode == DebugMode::Null)) {
            _debugMode = DebugMode::Null;
        }

        ImGui::SameLine();
        if (ImGui::RadioButton("select##input", _debugMode == DebugMode::Select)) {
            _debugMode = DebugMode::Select;
        }

        if (ImGui::RadioButton("put_obj##input", _debugMode == DebugMode::PutObject)) {
            _debugMode = DebugMode::PutObject;
        }

        ImGui::SameLine();

        static int select_obj_index = 0;
        const auto& cfgs = ObjectManager::inst().getAllObjectCfgIds();
        _selectCfgId = cfgs[select_obj_index];

        ImGui::SetNextItemWidth(150);
        if (ImGui::BeginCombo("##combo_cfgs", cfgs[select_obj_index].c_str()))
        {
            for (int n = 0; n < cfgs.size(); n++)
            {
                bool is_selected = (select_obj_index == n);
                if (ImGui::Selectable(cfgs[n].c_str(), is_selected))
                {
                    _selectCfgId = cfgs[n];
                    select_obj_index = n;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();

        static int select_camp_index = 0;
        StringVector campstr = {"official", "rebel", "gangster", "civilian"};

        ImGui::SetNextItemWidth(150);
        if (ImGui::BeginCombo("##camp_cfgs", campstr[select_camp_index].c_str()))
        {
            for (int n = 0; n < campstr.size(); n++)
            {
                bool is_selected = (select_camp_index == n);
                if (ImGui::Selectable(campstr[n].c_str(), is_selected))
                {
                    _campSide = getCampSide(campstr[n]);
                    select_camp_index = n;
                }
            }
            ImGui::EndCombo();
        }

        ImGui::Separator();

        drawSkillWindow();

        ImGui::Separator();

        drawSelectEntityProps();

        ImGui::Separator();
        ImGui::Text("bubble test");

        static int selectEmotionIndex = 0;
        if (!_emotionNames.empty())
        {
            if (selectEmotionIndex >= _emotionNames.size())
            {
                selectEmotionIndex = 0;
            }

            ImGui::SetNextItemWidth(150);
            if (ImGui::BeginCombo("##emotion_cfgs", _emotionNames[selectEmotionIndex].c_str()))
            {
                for (int n = 0; n < _emotionNames.size(); n++)
                {
                    bool is_selected = (selectEmotionIndex == n);
                    if (ImGui::Selectable(_emotionNames[n].c_str(), is_selected))
                    {
                        selectEmotionIndex = n;
                    }
                }
                ImGui::EndCombo();
            }
        }
        else
        {
            ImGui::Text("no emotion");
        }

        static char bubbleText[128] = "";
        ImGui::InputText("##bubble_text", bubbleText, sizeof(bubbleText));

        if(_context->registry().valid(_selectEntity))
        {
            if(ImGui::Button("Send Bubble"))
            {
                EvtShowBubble evt;
                evt.actor = _selectEntity;
                evt.text = bubbleText;
                if (!_emotionNames.empty())
                {
                    evt.emotion = _emotionNames[selectEmotionIndex];
                }
                _context->dispatcher().trigger(evt);
            }
        }

        ImVec2 winpos = ImGui::GetWindowPos();
        ImVec2 winsize = ImGui::GetWindowSize();
        _windowPos = {winpos.x, winpos.y};
        _windowSize = {winsize.x, winsize.y};
    }
    ImGui::End();

    if (_showSkyWindow)
    {
        drawSkyWindow();
    }

    if (_showCameraWindow)
    {
        drawCameraWindow();
    }

    if (_showStoryWindow)
    {
        drawStoryWindow();
    }

    if (_showEffectWindow)
    {
        drawEffectWindow();
    }
}

void ImFormDebug::drawSceneInfo()
{
    auto ent_num = _context->registry().storage<entt::entity>().size();

    ImGui::Separator();

    ImGui::Text("entt::entities: %lu", ent_num);
    ImGui::Text("scene objects: %lu", _context->scene().sceneObjectCount());

    ImGui::Dummy(ImVec2(0, 10));
        
    ImGui::TextColored(ImVec4(1, 1, 0, 1), "grid: {%d, %d}", _curGridInfo.grid.x, _curGridInfo.grid.y);
    ImGui::TextColored(ImVec4(1, 1, 0, 1), "objs: %lu", _curGridInfo.objs.size());
}

void ImFormDebug::drawEffectWindow()
{
    ImGui::Begin("effect", &_showEffectWindow);

    if (_selectEntity == entt::null || !_context->registry().valid(_selectEntity))
    {
        ImGui::Text("select an object first");
        ImGui::End();
        return;
    }

    ImGui::Text("target: %u", (unsigned)_selectEntity);
    ImGui::Separator();

    const auto& effects = EffectManager::inst().effects();

    _effectNames.clear();
    _effectNamePtrs.clear();
    for (const auto& effect : effects)
    {
        _effectNames.push_back(effect.first);
    }
    for (auto& name : _effectNames)
    {
        _effectNamePtrs.push_back(name.c_str());
    }

    if (_effectNames.empty())
    {
        ImGui::Text("no effects");
        ImGui::End();
        return;
    }

    if (_selectEffectIndex < 0 || _selectEffectIndex >= (int)_effectNames.size())
    {
        _selectEffectIndex = 0;
    }

    ImGui::ListBox("##effects", &_selectEffectIndex, _effectNamePtrs.data(), (int)_effectNamePtrs.size(), 12);

    ImGui::Dummy(ImVec2(0.0f, 8.0f));

    const bool hasSelection = _selectEffectIndex >= 0 && _selectEffectIndex < (int)_effectNames.size();
    std::string selectedName;
    if (hasSelection)
    {
        selectedName = _effectNames[_selectEffectIndex];
    }

    const ImVec2 buttonSize(120.0f, ImGui::GetFrameHeight() * 2.0f);

    ImGui::BeginDisabled(!hasSelection);

    if (ImGui::Button("start", buttonSize))
    {
        EffectManager::inst().createEffectOnEntity(_selectEntity, selectedName);
    }

    ImGui::SameLine();
    if (ImGui::Button("stop", buttonSize))
    {
        EffectManager::inst().removeEffectFromEntity(_selectEntity, selectedName);
    }

    ImGui::EndDisabled();

    ImGui::SameLine();
    if (ImGui::Button("reload", buttonSize))
    {
        EffectManager::inst().reload();
        _selectEffectIndex = 0;
    }

    ImGui::End();
}

void ImFormDebug::drawStoryWindow()
{
    ImGui::Begin("story", &_showStoryWindow);

    const auto& stories = StoryManager::inst().getStories();
    if (stories.empty())
    {
        ImGui::Text("no story");
        ImGui::End();
        return;
    }

    std::vector<const StoryConfig*> storyList;
    storyList.reserve(stories.size());
    for (const auto& [name, story] : stories)
    {
        storyList.push_back(&story);
    }

    static int selectStoryIndex = 0;
    if (selectStoryIndex >= storyList.size())
    {
        selectStoryIndex = 0;
    }

    const StoryConfig* story = storyList[selectStoryIndex];
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo("story##story_select", story->name.c_str()))
    {
        for (int i = 0; i < storyList.size(); i++)
        {
            bool selected = (selectStoryIndex == i);
            if (ImGui::Selectable(storyList[i]->name.c_str(), selected))
            {
                selectStoryIndex = i;
            }
        }
        ImGui::EndCombo();
    }

    story = storyList[selectStoryIndex];
    ImGui::Text("desc: %s", story->desc.c_str());

    std::vector<std::string> storyActors;
    for (const auto& dialogue : story->dialogue)
    {
        if (std::find(storyActors.begin(), storyActors.end(), dialogue.actor) == storyActors.end())
        {
            storyActors.push_back(dialogue.actor);
        }
    }

    struct DebugStoryActor
    {
        std::string name;
        entt::entity entity = entt::null;
    };

    std::vector<DebugStoryActor> sceneActors;
    auto view = _context->registry().view<CompNameId, CompComm>();
    for (auto ent : view)
    {
        const auto& comm = view.get<CompComm>(ent);
        if (comm.type != ObjectType::Role)
        {
            continue;
        }

        const auto& name = view.get<CompNameId>(ent);
        std::string actorName = name.name.empty() ? name.cfg_id : name.name;
        if (actorName.empty())
        {
            actorName = std::format("entity_{}", entt::to_integral(ent));
        }
        sceneActors.push_back({ actorName, ent });
    }

    static std::string selectedStoryName;
    static std::map<std::string, entt::entity> selectedActors;
    if (selectedStoryName != story->name)
    {
        selectedStoryName = story->name;
        selectedActors.clear();
    }

    std::map<std::string, entt::entity> params;
    for (const auto& actor : storyActors)
    {
        if (!selectedActors.contains(actor) && !sceneActors.empty())
        {
            selectedActors[actor] = sceneActors.front().entity;
        }

        entt::entity selected = selectedActors.contains(actor) ? selectedActors[actor] : entt::null;
        std::string preview = "none";
        for (const auto& sceneActor : sceneActors)
        {
            if (sceneActor.entity == selected)
            {
                preview = sceneActor.name;
                break;
            }
        }

        ImGui::SetNextItemWidth(220);
        auto label = actor + "##story_actor";
        if (ImGui::BeginCombo(label.c_str(), preview.c_str()))
        {
            for (const auto& sceneActor : sceneActors)
            {
                bool isSelected = (sceneActor.entity == selected);
                if (ImGui::Selectable(sceneActor.name.c_str(), isSelected))
                {
                    selectedActors[actor] = sceneActor.entity;
                    _context->dispatcher().trigger(EvtObjectSelection{ sceneActor.entity });
                }
            }
            ImGui::EndCombo();
        }

        if (selectedActors.contains(actor) && _context->registry().valid(selectedActors[actor]))
        {
            params[actor] = selectedActors[actor];
        }
    }

    bool canStart = (params.size() == storyActors.size());
    if (!canStart)
    {
        ImGui::TextColored(ImVec4(1, 0, 0, 1), "select all story actors first.");
    }

    if (!canStart)
    {
        ImGui::BeginDisabled();
    }
    if (ImGui::Button("start"))
    {
        _context->dispatcher().trigger(EvtStartStory{ story->name, params });
    }
    if (!canStart)
    {
        ImGui::EndDisabled();
    }

    ImGui::End();
}
    
void ImFormDebug::drawSelectEntityProps()
{
    if(!_context->registry().valid(_selectEntity))
    {
        return;
    }

    auto pDisplay = _context->registry().try_get<CompDisplay>(_selectEntity);
    if (pDisplay)
    {
        const char* layerNames[] = { "bottom", "middle", "top" };
        int selectLayerIndex = 1;
        switch (pDisplay->layer)
        {
        case DisplayLayer::Bottom:
            selectLayerIndex = 0;
            break;
        case DisplayLayer::Middle:
            selectLayerIndex = 1;
            break;
        case DisplayLayer::Top:
            selectLayerIndex = 2;
            break;
        }

        ImGui::Text("display layer");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(150);
        if (ImGui::BeginCombo("##display_layer", layerNames[selectLayerIndex]))
        {
            for (int n = 0; n < 3; n++)
            {
                bool isSelected = (selectLayerIndex == n);
                if (ImGui::Selectable(layerNames[n], isSelected))
                {
                    DisplayLayer layer = DisplayLayer::Middle;
                    switch (n)
                    {
                    case 0:
                        layer = DisplayLayer::Bottom;
                        break;
                    case 1:
                        layer = DisplayLayer::Middle;
                        break;
                    case 2:
                        layer = DisplayLayer::Top;
                        break;
                    }

                    ObjectManager::inst().setObjectDisplayLayer(_selectEntity, layer);
                }
            }
            ImGui::EndCombo();
        }
    }

    std::map<std::string, std::string> props;

    auto pbase = _context->registry().try_get<CompBaseProp>(_selectEntity);
    if(pbase)
    {
        props.insert({ "lv", std::to_string(pbase->lv) });
        props.insert({ "exp", std::to_string(pbase->exp) });
        props.insert({ "str", std::to_string(pbase->str) });
        props.insert({ "cst", std::to_string(pbase->cst) });
        props.insert({ "dex", std::to_string(pbase->dex) });
        props.insert({ "met", std::to_string(pbase->met) });
    }
    auto pfight = _context->registry().try_get<CompFightProp>(_selectEntity);
    if (pfight)
    {
        props.insert({ "hp", std::to_string(pfight->hp) });
        props.insert({ "hpm", std::to_string(pfight->hpm) });
        props.insert({ "hpr", std::to_string(pfight->hpr) });
        props.insert({ "atk", std::to_string(pfight->atk) });
        props.insert({ "def", std::to_string(pfight->def) });
        props.insert({ "mvs", std::to_string(pfight->mvs) });
        props.insert({ "ats", std::to_string(pfight->ats) });
        props.insert({ "atd", std::to_string(pfight->atd) });
        props.insert({ "crt", std::to_string(pfight->crt) });
        props.insert({ "par", std::to_string(pfight->par) });
    }

    if(ImGui::BeginTable("props", 2))
    {
        ImGui::TableSetupColumn("name");
        ImGui::TableSetupColumn("value");
        ImGui::TableHeadersRow();

        for(auto& [name, value] : props)
        {
            ImGui::TableNextRow();

            ImGui::TableNextColumn();
            ImGui::Text(name.c_str());

            ImGui::TableNextColumn();
            ImGui::Text(value.c_str());
        }
        ImGui::EndTable();
    }
}

void ImFormDebug::roleExecSkill(entt::entity skill)
{
    if (_selectEntity == entt::null ||
        _context->registry().valid(_selectEntity) == false)
    {
        return;
    }

    auto& trans = _context->registry().get<CompTransform>(_selectEntity);
    auto& rolePos = trans.position;

    auto& compName = _context->registry().get<CompNameId>(skill);
    auto& compSkill = _context->registry().get<CompSkillComm>(skill);

    // ����ҪĿ��
    if (compSkill.type == SkillType::Other)
    {
        LogInfo("skill ({}) need NO enmey.", compName.cfg_id);
        _context->dispatcher().trigger(EvtMotionSwitchState{ _selectEntity, MotionState::Paused });
        _context->dispatcher().trigger(EvtCastSkillToObject{ _selectEntity, entt::null, skill});
        return;
    }

    // ��ҪĿ�꣬Ѱ��Ŀ��
    auto dis = compSkill.distance;
    auto& objects = _context->scene().getObjectsInCircle(rolePos, dis);
    for (auto& [dis, target] : objects) 
    {
        if (target == _selectEntity) { 
            continue; 
        }

        auto pdead = _context->registry().try_get<CompDead>(target);
        if (pdead) { 
            continue; 
        }

        auto pCompComm = _context->registry().try_get<CompComm>(target);
        if (pCompComm && pCompComm->type == ObjectType::Role)  {
            
            _context->dispatcher().trigger(EvtMotionSwitchState{ _selectEntity, MotionState::Paused});
            _context->dispatcher().trigger(EvtCastSkillToObject{_selectEntity, target, skill});
            return;
        }
    }

    LogInfo("skill ({}) find enemy faild.", compName.cfg_id);
}

void ImFormDebug::drawCameraWindow()
{
    ImGui::Begin("camera");

    ImGui::Text("shake");
    ImGui::Separator();

    static int duration = 0;
    ImGui::SliderInt("ms##camerashake", &duration, 100, 10000);

    static int freq = 0;
    ImGui::SliderInt("freq##camerashake", &freq, 1, 200);

    static int ampl = 0;
    ImGui::SliderInt("ampl##camerashake", &ampl, 10, 300);

    if (ImGui::Button("shake !")) 
    {
        _context->camera().shake(duration, freq, ampl);
    }

    ImGui::End();
}

void ImFormDebug::drawSkyWindow()
{
    ImGui::Begin("sky");

    static ImVec4 color;
    ImGui::ColorPicker4("color", (float*)& color);

    static int selectindex = 0;
    if (ImGui::BeginCombo("particle", _particleNames[selectindex]))
    {
        for (int i = 0; i < _particleNames.size(); i++)
        {
            bool select = (selectindex == i);
            if (ImGui::Selectable(_particleNames[i], &select))
            {
                selectindex = i;
            }
        }
        ImGui::EndCombo();
    }

    static int last = 2000;
    ImGui::SliderInt("last_ms", &last, 1000, 60000);

    static int fadein = 1000;
    ImGui::SliderInt("fadein_ms", &fadein, 1000, 10000);

    static int fadeout = 1000;
    ImGui::SliderInt("fadeout_ms", &fadeout, 1000, 10000);

    if (ImGui::Button("start"))
    {
        Color c = { color.x, color.y, color.z, color.w };
        std::string particle = _particleNames[selectindex];

		SkyEffectParam skyParam;
		skyParam.color = c;
		skyParam.fadeInMs = fadein;
		skyParam.lastMs = last;
		skyParam.fadeOutMs = fadeout;
		skyParam.particle = particle;
        _context->objectManager().createSkyEffect(skyParam);
    }

    ImGui::End();
}

void ImFormDebug::drawSkillWindow()
{
    //ImGui::BeginChild("skills#child_wnd", {0,0}, ImGuiChildFlags_Borders);

    if (_selectEntity == entt::null ||
        _context->registry().valid(_selectEntity) == false)
    {
        //ImGui::EndChild();
        return;
    }

    auto pskills = _context->registry().try_get<CompSkills>(_selectEntity);
    if (!pskills) {
        return;
    }

    for (auto& skill_id : pskills->skills)
    {
        auto& compName = _context->registry().get<CompNameId>(skill_id);
        auto& compSkill = _context->registry().get<CompSkillComm>(skill_id);

        auto skill_name = std::format("{}##_btn", Trans(compName.name));
        if (ImGui::Button(skill_name.c_str()))
        {
            roleExecSkill(skill_id);
        }
    }

    //ImGui::EndChild();
}

}
