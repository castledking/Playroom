#include "Runtime/TrackSurface.h"
#include "Core/TrackMesh.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"

UStaticMesh* MakeTrackSurface(const play::RailDef& Definition, bool bRaised, int Branch, UMaterialInterface* Material)
{
    const auto Data = play::trackMesh(Definition, bRaised, Branch);
    if (Data.indices.empty())
    {
        return nullptr;
    }
    FMeshDescription Description;
    FStaticMeshAttributes(Description).Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Description);
    Builder.SetNumUVLayers(1);
    Builder.ReserveNewVertices(int32(Data.vertices.size()));
    auto* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
    // AddMaterial also initializes the UV density used by streaming in cooked builds.
    const FPolygonGroupID Group = Builder.AppendPolygonGroup(Mesh->AddMaterial(Material));
    TArray<FVertexInstanceID> Instances;
    Instances.Reserve(int32(Data.vertices.size()));
    for (const auto& Vertex : Data.vertices)
    {
        const auto& P = Vertex.position;
        const auto& N = Vertex.normal;
        const FVector Normal(N.x, N.y, N.z);
        FVector Tangent, Bitangent;
        Normal.FindBestAxisVectors(Tangent, Bitangent);
        const auto Id = Builder.AppendInstance(Builder.AppendVertex({P.x, P.y, P.z}));
        Builder.SetInstanceTangentSpace(Id, Normal, Tangent, 1.f);
        const uint32 Tint = Vertex.color;
        const FColor RGB(uint8(Tint >> 16), uint8(Tint >> 8), uint8(Tint), 255);
        // The fast static mesh builder encodes colours as sRGB bytes. Vertex
        // colours in the material are sampled as linear, so store linear bytes.
        const auto LinearBytes = FLinearColor::FromSRGBColor(RGB).ToFColor(false);
        const auto C = FLinearColor::FromSRGBColor(LinearBytes);
        Builder.SetInstanceColor(Id, FVector4f(C.R, C.G, C.B, 1.f));
        Instances.Add(Id);
    }
    for (size_t I = 0; I < Data.indices.size(); I += 3)
    {
        Builder.AppendTriangle(Instances[Data.indices[I]], Instances[Data.indices[I + 1]],
                               Instances[Data.indices[I + 2]], Group);
    }

    UStaticMesh::FBuildMeshDescriptionsParams Options;
    Options.bFastBuild = true;
    Options.bMarkPackageDirty = false;
    Options.bCommitMeshDescription = false;
    return Mesh->BuildFromMeshDescriptions({&Description}, Options) ? Mesh : nullptr;
}
