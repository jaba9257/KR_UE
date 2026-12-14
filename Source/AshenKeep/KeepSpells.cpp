#include "KeepSpells.h"

#include "KeepGame.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace
{
    constexpr float BlastRadius = 290.f;
    constexpr float GravityRadius = 700.f;
    constexpr float FlyingGravityRadius = 410.f;

    bool Unblocked(const UWorld* World, const FVector& From, const FVector& To)
    {
        FHitResult Hit;
        return !World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic));
    }
}

AKeepSpell::AKeepSpell()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("EffectRoot"));
    Effect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SpellNiagara"));
    Effect->SetupAttachment(RootComponent);
    Effect->SetAutoActivate(false);
    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("SpellLight"));
    Light->SetupAttachment(RootComponent);
    Light->SetAttenuationRadius(660);
    Light->SetCastShadows(false);
    Light->SetVolumetricScatteringIntensity(1.2f);
}

void AKeepSpell::PlayEffect(const TCHAR* Name, float Diameter)
{
    const FString Path = FString::Printf(TEXT("/Game/Art/FX/%s.%s"), Name, Name);
    Effect->SetAsset(LoadObject<UNiagaraSystem>(nullptr, *Path));
    Effect->SetVariableVec2(TEXT("User.SpriteSize"), FVector2D(Diameter));
    Effect->Activate(true);
}

void AKeepSpell::Launch(AKeepHero* InCaster, const FVector& Direction, bool bSingularity)
{
    Caster = InCaster;
    Heading = Direction.GetSafeNormal();
    bGravity = bSingularity;
    PlayEffect(bGravity ? TEXT("NS_Singularity") : TEXT("NS_FireOrb"), bGravity ? 205.f : 113.f);
    Light->SetLightColor(bGravity ? FLinearColor(.31f,.19f,.92f) : FLinearColor(1.f,.24f,.025f));
    Light->SetIntensity(bGravity ? 2550.f : 4300.f);
    if (auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>())
        Game->PlaySound(bGravity ? TEXT("Singularity") : TEXT("Fire"), GetActorLocation());
}

void AKeepSpell::Impact(AKeepZombie* Direct, const FVector& At)
{
    SetActorLocation(At);
    bAnchored = true;
    Age = 0.f;
    auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>();
    if (bGravity)
    {
        PlayEffect(TEXT("NS_Singularity"), 330.f);
        if (Game)
            Game->PlaySound(TEXT("Singularity"), At, .8f);
        return;
    }

    PlayEffect(TEXT("NS_FireImpact"), 348.f);
    if (!Game)
        return;
    Game->PlaySound(TEXT("Impact"), At);
    if (IsValid(Direct) && Direct->IsAlive())
        Direct->ApplyFire(100, true);
    for (AKeepZombie* Zombie : Game->ZombiesInPlay())
    {
        if (!IsValid(Zombie) || Zombie == Direct || !Zombie->IsAlive())
            continue;
        const float Distance = FVector::Dist(Zombie->GetActorLocation(), At);
        if (Distance < BlastRadius && Unblocked(GetWorld(), At, Zombie->GetActorLocation()))
            Zombie->ApplyFire(48.f * (1.f - Distance / BlastRadius), false);
    }
}

void AKeepSpell::Pull(float DeltaSeconds, float Radius, float Speed)
{
    auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>();
    if (!Game || Game->bRunOver)
        return;
    const FVector Center = GetActorLocation();
    for (AKeepZombie* Zombie : Game->ZombiesInPlay())
        if (IsValid(Zombie) && Zombie->IsAlive() && FVector::DistSquared2D(Center, Zombie->GetActorLocation()) < FMath::Square(Radius)
            && Unblocked(GetWorld(), Center, Zombie->GetActorLocation()))
            Zombie->PullToward(Center, Radius, Speed, DeltaSeconds);
}

void AKeepSpell::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    if (bAnchored)
    {
        const float Duration = bGravity ? 2.45f : .63f;
        if (Age >= Duration)
        {
            Destroy();
            return;
        }
        const float Remaining = 1.f - Age / Duration;
        Light->SetIntensity((bGravity ? 6100.f : 10500.f) * FMath::Square(Remaining));
        if (bGravity)
        {
            Pull(DeltaSeconds, GravityRadius, 248.f * FMath::Min(1.f, Remaining * 3.f));
            Effect->SetVariableVec2(TEXT("User.SpriteSize"), FVector2D(330.f * FMath::Min(1.f, Remaining * 5.f)));
        }
        return;
    }

    const FVector From = GetActorLocation();
    if (Age >= (bGravity ? 1.40f : 1.80f))
    {
        Impact(nullptr, From);
        return;
    }
    const FVector Next = From + Heading * (bGravity ? 1380.f : 1760.f) * DeltaSeconds;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AshenOrb), false, Caster);
    FCollisionObjectQueryParams Channels(ECC_WorldStatic);
    Channels.AddObjectTypesToQuery(ECC_Pawn);
    FHitResult Hit;
    if (GetWorld()->SweepSingleByObjectType(Hit, From, Next, FQuat::Identity, Channels,
        FCollisionShape::MakeSphere(bGravity ? 24.f : 18.f), Query))
    {
        Impact(Cast<AKeepZombie>(Hit.GetActor()), Hit.Location - Heading * 9);
        return;
    }
    SetActorLocation(Next);
    if (bGravity)
        Pull(DeltaSeconds, FlyingGravityRadius, 117.f);
}
