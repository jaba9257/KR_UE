#include "KeepGame.h"

#include "KeepArena.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundWave.h"

namespace
{
    constexpr const TCHAR* SettingsSection = TEXT("AshenKeep.Audio");
    const TCHAR* Keys[] = { TEXT("Master"), TEXT("Effects"), TEXT("Ambience") };
}

void UKeepSession::Init()
{
    Super::Init();
    for (int32 Channel = 0; Channel < UE_ARRAY_COUNT(Keys); ++Channel)
    {
        GConfig->GetFloat(SettingsSection, Keys[Channel], Levels[Channel], GGameUserSettingsIni);
        Levels[Channel] = FMath::Clamp(Levels[Channel], 0.f, 1.f);
    }
    bStartPlaying = FParse::Param(FCommandLine::Get(), TEXT("AshenPlay"));
}

void UKeepSession::SetVolume(int32 Channel, float Value)
{
    if (Channel < 0 || Channel >= UE_ARRAY_COUNT(Keys))
        return;
    Levels[Channel] = FMath::Clamp(Value, 0.f, 1.f);
    GConfig->SetFloat(SettingsSection, Keys[Channel], Levels[Channel], GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

float UKeepSession::Volume(int32 Channel) const
{
    return Levels[Channel];
}

AKeepGameMode::AKeepGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = AKeepHero::StaticClass();
    PlayerControllerClass = AKeepController::StaticClass();
}

void AKeepGameMode::BeginPlay()
{
    Super::BeginPlay();
    Arena = GetWorld()->SpawnActor<AKeepArena>();
    for (const TCHAR* Name : { TEXT("Wind"), TEXT("Fire"), TEXT("Impact"), TEXT("Singularity"),
                              TEXT("Strike"), TEXT("Roar"), TEXT("Defeat") })
    {
        const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name);
        if (auto* Sound = LoadObject<USoundWave>(nullptr, *Path))
            Sounds.Add(Name, Sound);
    }
    if (auto* Wind = Cast<USoundWave>(Sounds.FindRef(TEXT("Wind"))))
    {
        Wind->bLooping = true;
        Ambience = UGameplayStatics::SpawnSound2D(this, Wind, .16f, 1.f, 0.f, nullptr, false, false);
        UpdateAmbience();
    }

    if (auto* Controller = Cast<AKeepController>(GetWorld()->GetFirstPlayerController()))
    {
        Controller->SetControlRotation(FRotator(-9, 0, 0));
        auto* Session = GetGameInstance<UKeepSession>();
        const bool bPlay = Session && Session->bStartPlaying;
        if (Session)
            Session->bStartPlaying = false;
        Controller->Show(bPlay ? EKeepScreen::Playing : EKeepScreen::Menu);
        if (bPlay)
            SpawnWave();
    }
}

bool AKeepGameMode::IsPlaying() const
{
    const auto* Controller = Cast<AKeepController>(GetWorld()->GetFirstPlayerController());
    return Controller && Controller->Screen == EKeepScreen::Playing && !bRunOver;
}

void AKeepGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bRunOver)
    {
        if (DefeatScreenAt > 0 && GetWorld()->GetTimeSeconds() >= DefeatScreenAt)
        {
            DefeatScreenAt = 0;
            if (auto* Controller = Cast<AKeepController>(GetWorld()->GetFirstPlayerController()))
                Controller->Show(EKeepScreen::Defeat);
        }
        return;
    }
    if (!IsPlaying())
        return;
    SurvivalSeconds += DeltaSeconds;
    Zombies.RemoveAll([](const TObjectPtr<AKeepZombie>& Enemy){ return !IsValid(Enemy); });
    int32 Alive = 0;
    for (const auto& Enemy : Zombies)
        Alive += Enemy->IsAlive() ? 1 : 0;
    if (Alive > 0)
        return;
    if (NextWave == 0)
        NextWave = GetWorld()->GetTimeSeconds() + 2.3f;
    if (GetWorld()->GetTimeSeconds() >= NextWave)
    {
        ++Wave;
        NextWave = 0;
        SpawnWave();
    }
}

void AKeepGameMode::SpawnWave()
{
    if (!Arena || Arena->SpawnPoints().IsEmpty())
        return;
    const auto& SpawnPoints = Arena->SpawnPoints();
    const APawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn();
    const FVector HeroPos = Pawn ? Pawn->GetActorLocation() : FVector(-1050, 0, 88);
    TArray<FVector> Positions;
    for (FVector Point : SpawnPoints)
        if (FVector::Dist2D(Point, HeroPos) > 590)
            Positions.Add(Point);
    if (Positions.IsEmpty())
        Positions = SpawnPoints;
    Positions.Sort([HeroPos](const FVector& L, const FVector& R)
    {
        return FVector::DistSquared2D(L, HeroPos) < FVector::DistSquared2D(R, HeroPos);
    });
    for (int32 Index = 0; Index < FMath::Min(3 + Wave, 16); ++Index)
    {
        FVector Position = Positions[Index % Positions.Num()];
        if (Wave == 1 && Index == 0)
            Position = FVector(-480, 330, 89);
        Position.Y += 84 * (Index / Positions.Num());
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
        if (auto* Enemy = GetWorld()->SpawnActor<AKeepZombie>(Position, (HeroPos - Position).GetSafeNormal2D().Rotation(), Params))
            Zombies.Add(Enemy);
    }
    UE_LOG(LogTemp, Display, TEXT("Ashen Keep: wave %d began (%d zombies)"), Wave, Zombies.Num());
}

void AKeepGameMode::CountKill()
{
    ++Kills;
}

void AKeepGameMode::OnHeroDeath(float AnimationLength)
{
    bRunOver = true;
    DefeatScreenAt = GetWorld()->GetTimeSeconds() + FMath::Max(.75f, AnimationLength);
    if (const APawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn())
        PlaySound(TEXT("Defeat"), Pawn->GetActorLocation(), 1.15f);
}

void AKeepGameMode::PlaySound(FName Name, const FVector& Position, float Gain) const
{
    auto* Sound = Sounds.FindRef(Name).Get();
    const auto* Session = GetGameInstance<UKeepSession>();
    if (!Sound || !Session)
        return;
    const APawn* Pawn = GetWorld()->GetFirstPlayerController()->GetPawn();
    const float Scale = Pawn ? 1.f / (1.f + FVector::Dist2D(Position, Pawn->GetActorLocation()) / 510.f) : 1.f;
    UGameplayStatics::PlaySoundAtLocation(this, Sound, Position,
        Session->Volume(0) * Session->Volume(1) * Gain * Scale);
}

void AKeepGameMode::UpdateAmbience()
{
    if (const auto* Session = GetGameInstance<UKeepSession>(); Session && Ambience)
        Ambience->SetVolumeMultiplier(Session->Volume(0) * Session->Volume(2) * .56f);
}
