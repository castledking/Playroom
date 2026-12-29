#pragma once

class UProceduralMeshComponent;

// Section 0 contains opaque hardware and bulbs, section 1 the translucent panes.
// Both are anchored at the centre of the foot on the desktop.
void BuildJadeLamp(UProceduralMeshComponent& Mesh);
