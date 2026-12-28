#pragma once

class UStaticMesh;
class UMaterialInterface;
namespace play { struct RailDef; }

UStaticMesh* MakeTrackSurface(const play::RailDef& Definition, bool bRaised, int Branch, UMaterialInterface* Material);
