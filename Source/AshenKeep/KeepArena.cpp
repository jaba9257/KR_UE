#include "KeepArena.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/PointLightComponent.h"

#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"



AKeepArena::AKeepArena()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("KeepRoot"));
}

void AKeepArena::BeginPlay()
{
    Super::BeginPlay();
    Build();
}

void AKeepArena::MakeTorch(const FVector& Position)
{
    if (TorchEffect)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TorchEffect, Position + FVector(0, 0, 36),
            FRotator::ZeroRotator, FVector(.82f, .82f, 1.16f), false);

    auto* Light = NewObject<UPointLightComponent>(this);
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(Position + FVector(0, 0, 57));
    Light->SetLightColor(FLinearColor(1.f, .32f, .11f));
    Light->SetAttenuationRadius(870);
    Light->SetSourceRadius(19);
    Light->SetCastShadows(true);
    Light->SetVolumetricScatteringIntensity(1.4f);
    Light->RegisterComponent();
    TorchLights.Add(Light);
}

void AKeepArena::Build()
{
    TorchEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Art/FX/NS_Torch.NS_Torch"));
    for (float Sign : { -1.f, 1.f })
    {
        for (float X : { -1630.f, -650.f, 440.f, 1520.f })
            MakeTorch(FVector(X, Sign * 1298, 238));
        for (float X : { -2075.f, 2075.f })
            MakeTorch(FVector(X, Sign * 532, 318));
    }
    for (FVector2D Center : { FVector2D(-680,-650), FVector2D(-240,645),
                            FVector2D(590,-650), FVector2D(1080,585) })
    {
        // The FBX axis conversion can mirror the authored Y coordinate.
        const auto HasPillar = [this](FVector2D Point)
        {
            return GetWorld()->LineTraceTestByObjectType(FVector(Point, 447), FVector(Point, 160),
                FCollisionObjectQueryParams(ECC_WorldStatic));
        };
        const FVector2D Mirrored(Center.X, -Center.Y);
        if (!HasPillar(Center) && HasPillar(Mirrored))
            Center = Mirrored;

        MakeTorch(FVector(Center.X, Center.Y, 445));
        RouteObstacles.Emplace(Center - FVector2D(198,198), Center + FVector2D(198,198));
        for (float X : { -224.f, 224.f })
            for (float Y : { -224.f, 224.f })
                Waypoints.Emplace(Center.X + X, Center.Y + Y, 96);
    }
    for (float X : { -1720.f, 0.f, 1740.f })
        for (float Y : { -1140.f, 1140.f })
            Entrances.Emplace(X, Y, 89);
    Entrances.Emplace(1930, 0, 89);

    auto* Moonlight = GetWorld()->SpawnActor<ADirectionalLight>(
        FVector(0, 0, 1900), FRotator(-49, -37, 0));
    auto* Moon = CastChecked<UDirectionalLightComponent>(Moonlight->GetLightComponent());
    Moon->SetMobility(EComponentMobility::Movable);
    Moon->SetIntensity(1.80f);
    Moon->SetForwardShadingPriority(2);
    Moon->SetLightColor(FLinearColor(.38f, .56f, 1.f));
    Moon->SetVolumetricScatteringIntensity(.73f);
    auto* FillActor = GetWorld()->SpawnActor<ADirectionalLight>(
        FVector(0, 0, 1200), FRotator(-22, 151, 0));
    auto* Fill = CastChecked<UDirectionalLightComponent>(FillActor->GetLightComponent());
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetIntensity(.29f);
    Fill->SetForwardShadingPriority(0);
    Fill->SetLightColor(FLinearColor(.55f, .66f, .85f));
    Fill->SetCastShadows(false);
    Fill->SetVolumetricScatteringIntensity(0);
    auto* FogActor = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 50), FRotator::ZeroRotator);
    auto* Fog = FogActor->GetComponent();
    Fog->SetFogDensity(.060f);
    Fog->SetFogHeightFalloff(.43f);
    Fog->SetSecondFogDensity(.034f);
    Fog->SetSecondFogHeightFalloff(1.35f);
    Fog->SetSecondFogHeightOffset(12.f);
    Fog->SetFogInscatteringColor(FLinearColor(.040f, .059f, .106f));
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogExtinctionScale(1.45f);
    Fog->SetVolumetricFogDistance(4200);
}

void AKeepArena::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Time = GetWorld()->GetTimeSeconds();
    for (int32 Index = 0; Index < TorchLights.Num(); ++Index)
    {
        const float Phase = Time * 9.5f + Index * 2.39f;
        const float Flicker = .88f + .09f * FMath::Sin(Phase) + .05f * FMath::Sin(Phase * 2.2f);
        TorchLights[Index]->SetIntensity(4550 * Flicker);
    }
}

bool AKeepArena::Clear(const FVector& A, const FVector& B) const
{
    const FVector Delta = B - A;
    for (const FBox2D& Obstacle : RouteObstacles)
    {
        const FBox Prism(FVector(Obstacle.Min, -50), FVector(Obstacle.Max, 600));
        if (FMath::LineBoxIntersection(Prism, A, B, Delta))
            return false;
    }
    return true;
}

TArray<FVector> AKeepArena::Route(const FVector& Start, const FVector& Goal) const
{
    if (Clear(Start, Goal))
        return { Goal };

    TArray<FVector> Nodes = Waypoints;
    const int32 Begin = Nodes.Add(Start);
    const int32 End = Nodes.Add(Goal);
    TArray<float> Costs;
    TArray<int32> Parents;
    TBitArray<> Closed(false, Nodes.Num());
    Costs.Init(TNumericLimits<float>::Max(), Nodes.Num());
    Parents.Init(INDEX_NONE, Nodes.Num());
    Costs[Begin] = 0;

    for (int32 Step = 0; Step < Nodes.Num(); ++Step)
    {
        int32 Best = INDEX_NONE;
        for (int32 Node = 0; Node < Nodes.Num(); ++Node)
            if (!Closed[Node] && Costs[Node] < TNumericLimits<float>::Max() &&
                (Best == INDEX_NONE || Costs[Node] < Costs[Best]))
                Best = Node;
        if (Best == INDEX_NONE || Best == End)
            break;
        Closed[Best] = true;
        for (int32 Node = 0; Node < Nodes.Num(); ++Node)
        {
            if (Closed[Node] || !Clear(Nodes[Best], Nodes[Node]))
                continue;
            const float Cost = Costs[Best] + FVector::Dist2D(Nodes[Best], Nodes[Node]);
            if (Cost < Costs[Node])
            {
                Costs[Node] = Cost;
                Parents[Node] = Best;
            }
        }
    }

    TArray<FVector> Path;
    for (int32 Node = End; Node != Begin && Node != INDEX_NONE; Node = Parents[Node])
        Path.Insert(Nodes[Node], 0);
    return Path;
}
