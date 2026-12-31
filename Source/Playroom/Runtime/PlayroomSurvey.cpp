#include "Runtime/PlayroomSurvey.h"

#if !UE_BUILD_SHIPPING
#include "Camera/CameraComponent.h"
#include "UnrealClient.h"

// Reference camera positions for the layout produced by MakeGrandTour.
FPlayroomSurvey::FPlayroomSurvey() : Prefix(TEXT("RailFit"))
{
    // Capture consecutive frames after exposure and temporal history settle.
    // Use -UseFixedTimeStep -fps=60 to compare subpixel motion across runs.
    if (FParse::Param(FCommandLine::Get(), TEXT("PlayroomDistantMotionSurvey")))
    {
        bDistant = true;
        for (int32 Frame = 0; Frame < 32; ++Frame)
        {
            Views.Add({FString::Printf(TEXT("Distant%02d"), Frame), {{90, 310, 100}, 0, -9, 86}});
        }
        return;
    }
    // Compare the same moving train at fixed frame counts. Run Grand Tour
    // with -PlayroomRailSurvey=<slot> -PlayroomMotionSurvey -UseFixedTimeStep -fps=60.
    if (FParse::Param(FCommandLine::Get(), TEXT("PlayroomMotionSurvey")))
    {
        bMotion = true;
        Views.Add({TEXT("Moving"), {{220, 264, 32}, -110, -29, 59}});
        Views.Add({TEXT("Passing"), {{220, 264, 32}, -110, -29, 59}});
        return;
    }
    Views.Add({TEXT("Bridge"), {{357, 179, 53}, -128, -28, 70}});
    Views.Add({TEXT("Corner"), {{378, 183, 48}, 130, -34, 66}});
    Views.Add({TEXT("Points"), {{302, 277, 53}, 46, -34, 70}});
    Views.Add({TEXT("Mountain"), {{453, 472, 89}, -166, -29, 68}});
    Views.Add({TEXT("Overview"), {{35, 96, 232}, 39, -38, 77}});
}

FPlayroomSurvey::FPlayroomSurvey(const play::Room& Room)
    : Width(Room.width), Depth(Room.depth)
{
    const double X = Room.closetX(), Y = Room.shortWall();
    const auto Phone = Room.phoneSpot();
    for (const auto& Item : Room.objects)
    {
        if (Item.key == "desk.lamp")
        {
            const auto Lamp = Item.pose.pos;
            Views.Add({TEXT("Lamp"), {{Lamp.x - 8, Lamp.y + 93, Lamp.z + 29}, -85, -1, 67}});
            break;
        }
    }
    Views.Add({TEXT("Phone"), {{Phone.x + 14, Phone.y - 48, Phone.z + 46}, 105, -37, 50}});
    Views.Add({TEXT("Ledge"), {{Phone.x, Width - 403, 152}, 90, -3, 90}});
    Views.Add({TEXT("Futon"), {{Depth - 401, Room.futonY() - 43, 132}, 7, -3, 80}});
    Views.Add({TEXT("Desk"), {{235, 286, 150}, -92, -8, 90}});
    Views.Add({TEXT("Entrance"), {{10, Room.spawn.y, 153}, 33, -9, 103}});
    Views.Add({TEXT("Opposite"), {{Depth - 69, Width - 70, 162}, -118, -10, 104}});
    Views.Add({TEXT("Slope"), {{Room.recessDepth + 195, Y - 280, 128}, 136, 0, 94}});
    Views.Add({TEXT("Closet"), {{X + 18, Y + 24, 94}, 105, -5, 105}, true});
    const double Bay = Room.stairCenterX();
    Views.Add({TEXT("Turn"), {{-3, Y + Room.closetDepth - 29, 94}, -87, -10, 103}, true});
    Views.Add({TEXT("UnderStairs"), {{Bay - 14, Y + 142, 88}, -84, -6, 99}, true});
    Views.Add({TEXT("Ridge"), {{Bay + 15, Y + 75, 56}, -98, -16, 89}, true});
    Views.Add({TEXT("Landing"), {{Room.recessDepth + 68, Y - 255, 116}, 126, 1, 86}});
    Views.Add({TEXT("Stairs"), {{Bay, Room.stairFoot() - 104, 145}, 87, 3, 87}});
    const double Mid = (Room.stairOutsideX() + Depth) / 2;
    Depth -= Room.stairOutsideX();
    Views.Add({TEXT("Cutaway"), {{Mid - 1100 / FMath::Tan(play::rad(55)), Width / 2, 1155}, 0, -55}, true, true});
    Views.Add({TEXT("Plan"), {{Mid, Width / 2, 1150}, 0, -90}, true, true});

    // Cut the actual walls below the door heads for the orthographic views.
    // Keep the original room, lights, furniture, collisions and door animation.
    const double Cut = Room.ledgeHeight() + 1;
    for (auto Block : Room.shell)
    {
        // Lift the lower flight off the alcove, including any steps below the
        // cut plane. Keep the stair walls, floor, baseboards and threshold.
        const auto& P = Block.center;
        const bool AboveBay = P.x > Room.stairOutsideX() && P.x < Room.stairWallX &&
                              P.y > Room.stairFoot() + Room.stairRun() && P.y < Y && P.z > 8;
        if (AboveBay || P.z - Block.size.z / 2 >= Cut || Block.traceOnly)
        {
            continue;
        }
        if (Block.center.z + Block.size.z / 2 > Cut)
        {
            const double Bottom = Block.center.z - Block.size.z / 2;
            Block.size.z = Cut - Bottom;
            Block.center.z = (Cut + Bottom) / 2;
        }
        Section.push_back(Block);
    }
}

void FPlayroomSurvey::Update(play::Frame& Frame, play::Sandbox& Session, UCameraComponent& Eyes, double Aspect)
{
    if (bRequested && !FScreenshotRequest::IsScreenshotRequested())
    {
        ++Index;
        Frames = 0;
        bRequested = false;
    }
    if (!Views.IsValidIndex(Index))
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    const auto& Shot = Views[Index];
    if (Frames++ == 0)
    {
        Started = FPlatformTime::Seconds();
        if (Shot.bOpenDoor && !Session.layout().open)
        {
            Session.operate(-1);
        }
    }
    Frame.hud.clear();
    Frame.camera = Shot.Camera;
    if (Shot.bCutaway)
    {
        Eyes.SetProjectionMode(ECameraProjectionMode::Orthographic);
        Eyes.SetAutoCalculateOrthoPlanes(false);
        Eyes.SetUpdateOrthoPlanes(false);
        Eyes.SetOrthoNearClipPlane(1.f);
        Eyes.SetOrthoFarClipPlane(2400.f);
        Eyes.SetOrthoWidth(float(FMath::Max(Width + 65, (Depth + 72) * Aspect)));
        Frame.parts.front().shapes = &Section;
        ++Frame.revision;
    }
    // Allow the door, exposure and temporal history to settle after each cut.
    const bool bReady = bDistant ? (Index > 0 || Frames >= 60) :
                        bMotion ? Frames >= (Index == 0 ? 80 : 32) :
                        Frames > 35 && FPlatformTime::Seconds() - Started > 2.5;
    if (!bRequested && bReady)
    {
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%s.png"), Prefix, *Shot.Name), false, false);
        bRequested = true;
    }
}
#endif
