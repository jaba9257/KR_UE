#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KeepArena.generated.h"

class UNiagaraSystem;
class UPointLightComponent;

UCLASS()
class AKeepArena : public AActor
{
    GENERATED_BODY()

public:
    AKeepArena();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    TArray<FVector> Route(const FVector& Start, const FVector& Goal) const;
    const TArray<FVector>& SpawnPoints() const { return Entrances; }

private:
    void Build();
    void MakeTorch(const FVector& Position);
    bool Clear(const FVector& A, const FVector& B) const;

    UPROPERTY()
    TObjectPtr<UNiagaraSystem> TorchEffect;
    UPROPERTY()
    TArray<TObjectPtr<UPointLightComponent>> TorchLights;
    TArray<FBox2D> RouteObstacles;
    TArray<FVector> Waypoints;
    TArray<FVector> Entrances;
};
