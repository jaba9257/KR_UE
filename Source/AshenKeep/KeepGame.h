#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "KeepGame.generated.h"

class UAnimSequence;
class UCameraComponent;
class UAudioComponent;
class UMaterialInterface;
class UPointLightComponent;
class USphereComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class USoundBase;
class AKeepArena;
class AKeepGameMode;
class AKeepHero;
class AKeepZombie;

UENUM()
enum class EKeepScreen : uint8 { Menu, Playing, Pause, Sound, Defeat };

UCLASS()
class UKeepSession : public UGameInstance
{
    GENERATED_BODY()

public:
    virtual void Init() override;
    void SetVolume(int32 Channel, float Value);
    float Volume(int32 Channel) const;
    bool bStartPlaying = false;

private:
    float Levels[3] = { 0.8f, 0.85f, 0.65f };
};

UCLASS()
class UKeepAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category="Pose")
    TObjectPtr<UAnimSequence> Clip;
    UPROPERTY(BlueprintReadOnly, Category="Pose")
    float ClipTime = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Pose")
    TObjectPtr<UAnimSequence> PreviousClip;
    UPROPERTY(BlueprintReadOnly, Category="Pose")
    float PreviousTime = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Pose")
    float Blend = 1.f;
};

UCLASS()
class UKeepAssetTools : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="Ashen Keep")
    static bool CreateAnimationBlueprint(USkeletalMesh* Mesh, const FString& PackageName);

    UFUNCTION(BlueprintCallable, Category="Ashen Keep")
    static bool CreateNiagaraEffect(const FString& Name, UMaterialInterface* Main, UMaterialInterface* Distortion);
};

UCLASS()
class AKeepFighter : public ACharacter
{
    GENERATED_BODY()

public:
    AKeepFighter();
    virtual void Tick(float DeltaSeconds) override;
    bool IsAlive() const { return Health > 0.f; }
    float Health = 100.f;

protected:
    void LoadFighter(const TCHAR* Name);
    float Pose(FName Name, bool bLoop, bool bRestart = false);
    void StopForDeath();
    void UpdateLocomotion();

private:
    UPROPERTY()
    TMap<FName, TObjectPtr<UAnimSequence>> Clips;
    UPROPERTY()
    TObjectPtr<UAnimSequence> CurrentClip;
    UPROPERTY()
    TObjectPtr<UAnimSequence> LastClip;
    float CurrentTime = 0.f;
    float LastTime = 0.f;
    float BlendTime = 0.14f;
    bool bLoopClip = true;
    bool bHeroMesh = false;
};

UCLASS()
class AKeepHero : public AKeepFighter
{
    GENERATED_BODY()

public:
    AKeepHero();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    void ReceiveStrike(float Damage);
    float SpellRemaining(bool bSingularity) const;

private:
    void MoveForward(float Value);
    void MoveRight(float Value);
    void LookUp(float Value);
    void LookRight(float Value);
    void Fire();
    void Singularity();
    void StartSpell(bool bSingularity);
    void ReleaseSpell(bool bSingularity);
    bool CanPlay() const;

    UPROPERTY()
    TObjectPtr<USpringArmComponent> SpringArm;
    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;
    UPROPERTY()
    TObjectPtr<UPointLightComponent> Lantern;
    float FireReady = 0.f;
    float SingularityReady = 0.f;
    float HurtUntil = 0.f;
    float CastUntil = 0.f;
    float ReleaseTime = 0.f;
    bool bPendingSpell = false;
    bool bPendingSingularity = false;
};

UENUM()
enum class EKeepZombieState : uint8 { Idle, Chase, Roar, Attack, Stagger, Dead };

UCLASS()
class AKeepZombie : public AKeepFighter
{
    GENERATED_BODY()

public:
    AKeepZombie();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void ApplyFire(float Damage, bool bDirect);
    void PullToward(const FVector& Center, float Radius, float Speed, float DeltaSeconds);

private:
    void Switch(EKeepZombieState Next, FName Animation, bool bLoop);
    void Pursue(AKeepHero& Hero, float DeltaSeconds);
    void UpdateAttack(AKeepHero& Hero, float Now);
    void OnHandOverlap();
    void MoveHandVolume();

    UPROPERTY()
    TObjectPtr<USphereComponent> HandVolume;
    UPROPERTY()
    TObjectPtr<AKeepHero> Target;
    FName HandBone;
    EKeepZombieState State = EKeepZombieState::Idle;
    TArray<FVector> Path;
    float ActionStart = 0.f;
    float ActionEnd = 0.f;
    float SlowUntil = 0.f;
    float NextRoute = 0.f;
    float AttackImpact = 0.f;
    bool bHitThisAttack = false;
    bool bFrenzy = false;
    bool bRoared = false;
};

UCLASS()
class AKeepController : public APlayerController
{
    GENERATED_BODY()

public:
    AKeepController();
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void Show(EKeepScreen NewScreen);
    void StartRun();
    void OpenMenu();
    void ExitGame();
    void OpenSound();
    void BackFromSound();
    void TogglePause();
    void UpdateSound();
    EKeepScreen Screen = EKeepScreen::Menu;

private:
    TSharedPtr<SWidget> Overlay;
    EKeepScreen PreviousScreen = EKeepScreen::Menu;
};

UCLASS(Config=Game)
class AKeepGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AKeepGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    bool IsPlaying() const;
    void CountKill();
    void OnHeroDeath(float AnimationLength);
    void PlaySound(FName Name, const FVector& Position, float Gain = 1.f) const;
    void UpdateAmbience();
    const TArray<TObjectPtr<AKeepZombie>>& ZombiesInPlay() const { return Zombies; }

    UPROPERTY(Config, EditAnywhere, Category="Opponents", meta=(ClampMin="100.0"))
    float DetectionRadius = 2300.f;
    UPROPERTY(Config, EditAnywhere, Category="Opponents", meta=(ClampMin="0.0"))
    float RoarRadius = 750.f;
    UPROPERTY()
    TObjectPtr<AKeepArena> Arena;

    int32 Kills = 0;
    int32 Wave = 1;
    float SurvivalSeconds = 0.f;
    bool bRunOver = false;

private:
    void SpawnWave();
    UPROPERTY()
    TArray<TObjectPtr<AKeepZombie>> Zombies;
    UPROPERTY()
    TMap<FName, TObjectPtr<USoundBase>> Sounds;
    UPROPERTY()
    TObjectPtr<UAudioComponent> Ambience;
    float NextWave = 0.f;
    float DefeatScreenAt = 0.f;
};
