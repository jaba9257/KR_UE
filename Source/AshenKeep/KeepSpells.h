#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KeepSpells.generated.h"

class AKeepHero;
class AKeepZombie;
class UNiagaraComponent;
class UPointLightComponent;

UCLASS()
class AKeepSpell : public AActor
{
    GENERATED_BODY()

public:
    AKeepSpell();
    void Launch(AKeepHero* InCaster, const FVector& Direction, bool bSingularity);
    virtual void Tick(float DeltaSeconds) override;

private:
    void Impact(AKeepZombie* Direct, const FVector& At);
    void Pull(float DeltaSeconds, float Radius, float Speed);
    void PlayEffect(const TCHAR* Name, float Diameter);

    UPROPERTY()
    TObjectPtr<AKeepHero> Caster;
    UPROPERTY()
    TObjectPtr<UPointLightComponent> Light;
    UPROPERTY()
    TObjectPtr<UNiagaraComponent> Effect;
    FVector Heading;
    float Age = 0.f;
    bool bGravity = false;
    bool bAnchored = false;
};
