#pragma once

#include "engine/camera.h"
#include "engine/application.h"

namespace game 
{
using namespace engine;

class GameCamera : public Camera, public signals::SlotHandler
{
public:
    GameCamera() = default;
    ~GameCamera() = default;
    GameCamera(const Vec2& pos, const Vec2& size) 
        : Camera(pos, size) {}
    
    void init(Application* app);

    void onUpdate(float delta) override;

    void setDragMode(bool dragable) { _dragMode = dragable; }

    void setMoveByKey(bool moveByKey) { _moveByKey = moveByKey; }

    // 平滑移动到目标位置（用于镜头跟随），每帧向目标逼近
    void MoveTo(const Vec2& target);

    // 镜头跟随移动速度（像素/秒）
    void setMoveSpeed(float speed) { _moveSpeed = speed; }

private:
    void onKeyDown(KeyCode keyCode);

    void onKeyUp(KeyCode keyCode);
    
    void onMouseLeftDrag(const Vec2& pos, const Vec2& delta);

    void onMouseWheel(const Vec2& pos, float dir);

    void onWindowResize(const Vec2& sz);

    void onWindowEvent(WindowEventType type, const Vec2& sz);

    void syncScreenSize(const Vec2& sz);

    void moveCamera(const Vec2& dir);

    void stopCamera();

    void moveHome();

    bool checkInputOK();
    
private:
    Application* _application = nullptr;
    
    bool _dragMode = false;
    bool _moveByKey = false;

    float _speed = 200.0f;
    Vec2 _vec = {0.0f, 0.0f};

    // 平滑移动目标
    Vec2 _moveToTarget = { 0.0f, 0.0f };
    bool _moveToActive = false;
    float _moveSpeed = 600.0f;
};



}