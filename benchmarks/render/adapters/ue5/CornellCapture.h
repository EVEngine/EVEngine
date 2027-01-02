#pragma once
// Call on the game thread with a two-sided unlit material (Vertex Color RGB -> Emissive).
#include "Components/SceneCaptureComponent2D.h"
#include "CoreMinimal.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ImageUtils.h"
#include "Json.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

inline bool CaptureCornell(UWorld* World, UMaterialInterface* Unlit, const FString& Path) {
    FString                 Text;
    TSharedPtr<FJsonObject> Data;
    if (!World || !Unlit || !FFileHelper::LoadFileToString(Text, *Path) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data) ||
        Data->GetStringField(TEXT("protocol")) != TEXT("cornell-v1"))
        return false;
    auto Position = [](const TArray<TSharedPtr<FJsonValue>>& P) {
        return FVector(-P[2]->AsNumber(), P[0]->AsNumber(), P[1]->AsNumber()) * 100;
    };
    TArray<FVector> Vertices;
    for (auto& V : Data->GetArrayField(TEXT("vertices"))) Vertices.Add(Position(V->AsArray()));
    AActor* Actor = World->SpawnActor<AActor>();
    if (!Actor) return false;
    auto* Mesh = NewObject<UProceduralMeshComponent>(Actor);
    Actor->SetRootComponent(Mesh);
    Mesh->RegisterComponent();
    auto* Camera               = NewObject<USceneCaptureComponent2D>(Actor);
    Camera->bCaptureEveryFrame = Camera->bCaptureOnMovement = false;
    Camera->RegisterComponent();
    Camera->SetWorldLocation(Position(Data->GetArrayField(TEXT("eye"))));
    Camera->FOVAngle            = Data->GetNumberField(TEXT("fov"));
    Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Camera->ShowOnlyComponent(Mesh);
    Camera->ShowFlags.SetAntiAliasing(false);
    Camera->ShowFlags.SetFog(false);
    Camera->ShowFlags.SetAtmosphere(false);
    Camera->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    auto* Target          = NewObject<UTextureRenderTarget2D>(Actor);
    int32 Size            = Data->GetNumberField(TEXT("size"));
    Target->ClearColor    = FLinearColor::Black;
    Target->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
    Target->UpdateResourceImmediate(true);
    Camera->TextureTarget = Target;
    bool Ok               = true;
    for (bool Ids : {false, true}) {
        int32 N = 0;
        for (auto& G : Data->GetArrayField(TEXT("groups"))) {
            auto          Group = G->AsObject();
            TArray<int32> Indices;
            for (auto& I : Group->GetArrayField(TEXT("indices"))) Indices.Add(I->AsNumber());
            auto& K = Group->GetArrayField(TEXT("Kd"));
            ++N;
            FColor Color =
                Ids ? FLinearColor::FromSRGBColor(FColor((N & 1) * 255, ((N >> 1) & 1) * 255, (N >> 2) * 127))
                          .ToFColor(false)
                    : FLinearColor(K[0]->AsNumber(), K[1]->AsNumber(), K[2]->AsNumber()).ToFColor(false);
            TArray<FColor> Colors;
            Colors.Init(Color, Vertices.Num());
            Mesh->CreateMeshSection(N - 1, Vertices, Indices, {}, {}, Colors, {}, false);
            Mesh->SetMaterial(N - 1, Unlit);
        }
        Camera->CaptureScene();
        TArray<FLinearColor> Linear;
        if (!Target->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Linear)) {
            Ok = false;
            break;
        }
        TArray<FColor> Pixels;
        for (auto& Pixel : Linear) {
            Pixel.A = 1;
            Pixels.Add(Pixel.ToFColor(true));
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(Size, Size, Pixels, Png);
        Ok &= Png.Num() > 0 && FFileHelper::SaveArrayToFile(
                                   Png, *(FPaths::GetPath(Path) / (Ids ? TEXT("ue5_ids.png") : TEXT("ue5.png"))));
    }
    Actor->Destroy();
    return Ok;
}
