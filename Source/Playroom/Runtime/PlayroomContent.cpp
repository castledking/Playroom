#include "Runtime/PlayroomContent.h"
#include "Core/Shapes.h"
#include "Core/Rail.h"

namespace
{
play::Vec3 Point(const FVector& V)
{
    return {V.X, V.Y, V.Z};
}
} // namespace

bool UPlayroomItem::Install(play::Room& Room) const
{
    const std::string Id = TCHAR_TO_UTF8(*Key);
    if (Id.empty() || Id.size() > 128 || Id == "engine" || Id == "car" || Id == "support" || Id == "strut" ||
        Id == "express" || Id == "coach" || Id.starts_with("bin."))
    {
        return false;
    }
    for (const auto& Existing : Room.items)
    {
        if (Existing.key == Id)
        {
            return false;
        }
    }
    if (!Paths.IsEmpty())
    {
        if (Vehicle != EPlayroomVehicle::None)
        {
            return false;
        }
        play::RailDef Track;
        Track.key = Id;
        Track.switchPort = SwitchSocket;
        Track.bufferLength = BufferLength;
        for (const auto& Socket : Sockets)
        {
            Track.ports.push_back({Point(Socket.Location), Socket.OutwardYaw, TCHAR_TO_UTF8(*Socket.Compatibility)});
        }
        for (const auto& Path : Paths)
        {
            if (!Sockets.IsValidIndex(Path.From) || (Path.To != -1 && !Sockets.IsValidIndex(Path.To)))
            {
                return false;
            }
            const FVector End = Path.To == -1 ? Path.Terminal : Sockets[Path.To].Location;
            Track.paths.emplace_back(Path.From, Path.To, Point(Sockets[Path.From].Location), Point(Path.FirstControl),
                                     Point(Path.SecondControl), Point(End), static_cast<play::Traffic>(Path.Travel));
        }
        if (!play::registerRail(std::move(Track)))
        {
            return false;
        }
        Room.railLabels[Id] = DisplayName.IsEmpty() ? Id : TCHAR_TO_UTF8(*DisplayName.ToString());
        return true;
    }
    if (play::rails().count(Id))
    {
        return false;
    }
    play::Item Item;
    Item.key = Id;
    Item.label = DisplayName.IsEmpty() ? Id : TCHAR_TO_UTF8(*DisplayName.ToString());
    Item.category = TCHAR_TO_UTF8(*Category);
    if (Vehicle != EPlayroomVehicle::None)
    {
        Item.category = "trains";
        Item.role = static_cast<play::VehicleRole>(Vehicle);
        if (Shapes.IsEmpty())
        {
            Item.shapes = play::vehicleShapes(Vehicle == EPlayroomVehicle::Engine);
        }
    }
    else if (Shapes.IsEmpty())
    {
        return false;
    }
    for (const auto& Shape : Shapes)
    {
        if (Shape.Size.GetMin() <= 0)
        {
            return false;
        }
        unsigned Rgb = (unsigned(Shape.Color.R) << 16) | (unsigned(Shape.Color.G) << 8) | Shape.Color.B;
        Item.shapes.push_back({Point(Shape.Center), Point(Shape.Size), Rgb, Shape.Rotation.Yaw, Shape.Rotation.Pitch,
                               Shape.Rotation.Roll, static_cast<play::Form>(Shape.Form), Shape.bSolid});
    }
    Room.items.push_back(std::move(Item));
    return true;
}
