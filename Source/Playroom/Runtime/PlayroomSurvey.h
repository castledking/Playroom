#pragma once
#include "Core/Sandbox.h"

class UCameraComponent;

// Development-only comparison shots for each revision of the measured room.
struct FPlayroomSurvey
{
    FPlayroomSurvey();
    explicit FPlayroomSurvey(const play::Room& Room);
    void Update(play::Frame& Frame, play::Sandbox& Session, UCameraComponent& Eyes, double Aspect);

private:
    struct FView
    {
        FString Name;
        play::Camera Camera;
        bool bOpenDoor = false;
        bool bCutaway = false;
    };
    TArray<FView> Views;
    const TCHAR* Prefix = TEXT("SplitEntry");
    play::Shapes Section;
    double Width = 0, Depth = 0;
    int32 Index = 0, Frames = 0;
    double Started = 0;
    bool bRequested = false, bMotion = false, bDistant = false;
};
