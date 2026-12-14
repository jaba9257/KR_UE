#include "KeepGame.h"

#include "KeepArena.h"
#include "KeepSpells.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

AKeepHero::AKeepHero()
{
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 470;
    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    SpringArm->SetupAttachment(RootComponent);
    SpringArm->TargetArmLength = 403;
    SpringArm->SocketOffset = FVector(0, 62, 27);
    SpringArm->SetRelativeLocation(FVector(0, 0, 49));
    SpringArm->bUsePawnControlRotation = true;
    SpringArm->bEnableCameraLag = true;
    SpringArm->CameraLagSpeed = 16;
    SpringArm->ProbeSize = 14;
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("PlayerCamera"));
    Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    Camera->SetFieldOfView(83);
    Lantern = CreateDefaultSubobject<UPointLightComponent>(TEXT("MageLight"));
    Lantern->SetupAttachment(RootComponent);
    Lantern->SetRelativeLocation(FVector(0, 0, 99));
    Lantern->SetLightColor(FLinearColor(.47f, .63f, 1.f));
    Lantern->SetAttenuationRadius(515);
    Lantern->SetIntensity(770);
    Lantern->SetCastShadows(false);
}

void AKeepHero::BeginPlay()
{
    Super::BeginPlay();
    LoadFighter(TEXT("Hero"));
    if (Controller)
        Controller->SetControlRotation(FRotator(-11, 0, 0));
}

void AKeepHero::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis(TEXT("Forward"), this, &AKeepHero::MoveForward);
    Input->BindAxis(TEXT("Right"), this, &AKeepHero::MoveRight);
    Input->BindAxis(TEXT("LookX"), this, &AKeepHero::LookRight);
    Input->BindAxis(TEXT("LookY"), this, &AKeepHero::LookUp);
    Input->BindAction(TEXT("Fire"), IE_Pressed, this, &AKeepHero::Fire);
    Input->BindAction(TEXT("Singularity"), IE_Pressed, this, &AKeepHero::Singularity);
}

bool AKeepHero::CanPlay() const
{
    const auto* PC = Cast<AKeepController>(Controller);
    return IsAlive() && PC && PC->Screen == EKeepScreen::Playing;
}

void AKeepHero::MoveForward(float Value)
{
    if (CanPlay() && GetWorld()->GetTimeSeconds() >= CastUntil)
        AddMovementInput(GetActorForwardVector(), Value);
}

void AKeepHero::MoveRight(float Value)
{
    if (CanPlay() && GetWorld()->GetTimeSeconds() >= CastUntil)
        AddMovementInput(GetActorRightVector(), Value);
}

void AKeepHero::LookUp(float Value)
{
    if (CanPlay())
        AddControllerPitchInput(Value * .44f);
}

void AKeepHero::LookRight(float Value)
{
    if (CanPlay())
        AddControllerYawInput(Value * .44f);
}

void AKeepHero::Fire() { StartSpell(false); }
void AKeepHero::Singularity() { StartSpell(true); }

float AKeepHero::SpellRemaining(bool bSingularity) const
{
    return FMath::Max(0.f, (bSingularity ? SingularityReady : FireReady) - GetWorld()->GetTimeSeconds());
}

void AKeepHero::StartSpell(bool bSingularity)
{
    const float Now = GetWorld()->GetTimeSeconds();
    if (!CanPlay() || Now < CastUntil || SpellRemaining(bSingularity) > 0)
        return;
    GetCharacterMovement()->StopMovementImmediately();
    const float Animation = Pose(bSingularity ? TEXT("SpellBurst") : TEXT("SpellCast"), false, true);
    const float Recovery = FMath::Clamp(Animation, .60f, 1.35f);
    CastUntil = Now + Recovery;
    ReleaseTime = Now + Recovery * (bSingularity ? .43f : .52f);
    if (bSingularity)
        SingularityReady = Now + 3.2f;
    else
        FireReady = Now + 1.45f;
    bPendingSpell = true;
    bPendingSingularity = bSingularity;
}

void AKeepHero::ReleaseSpell(bool bSingularity)
{
    const FVector Start = GetActorLocation() + FVector(0, 0, 28) + GetActorForwardVector() * 41;
    const FVector View = Camera->GetComponentLocation();
    FVector Aim = View + Camera->GetForwardVector() * 2400;
    FHitResult Hit;
    FCollisionObjectQueryParams Objects(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    if (GetWorld()->LineTraceSingleByObjectType(Hit, View, Aim, Objects, FCollisionQueryParams(SCENE_QUERY_STAT(Aim), false, this)))
        Aim = Hit.ImpactPoint;
    const FVector Direction = (Aim - Start).GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
    auto* Spell = GetWorld()->SpawnActor<AKeepSpell>(Start, Direction.Rotation());
    if (Spell)
        Spell->Launch(this, Direction, bSingularity);
}

void AKeepHero::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsAlive())
        return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (bPendingSpell && Now >= ReleaseTime)
    {
        bPendingSpell = false;
        ReleaseSpell(bPendingSingularity);
    }
    if (Now >= FMath::Max(CastUntil, HurtUntil))
        UpdateLocomotion();
}

void AKeepHero::ReceiveStrike(float Damage)
{
    if (!CanPlay())
        return;
    Health = FMath::Max(0.f, Health - Damage);
    if (auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>())
    {
        Game->PlaySound(TEXT("Strike"), GetActorLocation(), .8f);
        if (!IsAlive())
        {
            bPendingSpell = false;
            StopForDeath();
            bUseControllerRotationYaw = false;
            Game->OnHeroDeath(Pose(TEXT("Death"), false, true));
        }
        else if (GetWorld()->GetTimeSeconds() >= CastUntil)
        {
            HurtUntil = GetWorld()->GetTimeSeconds() + .36f;
            Pose(TEXT("GotHit"), false, true);
        }
    }
}

AKeepZombie::AKeepZombie()
{
    GetCharacterMovement()->MaxWalkSpeed = 152;
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    GetCapsuleComponent()->SetCapsuleRadius(32);
    HandVolume = CreateDefaultSubobject<USphereComponent>(TEXT("ClawHitbox"));
    HandVolume->SetupAttachment(RootComponent);
    HandVolume->InitSphereRadius(62);
    HandVolume->SetCollisionObjectType(ECC_WorldDynamic);
    HandVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    HandVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    HandVolume->SetGenerateOverlapEvents(true);
    HandVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AKeepZombie::BeginPlay()
{
    Super::BeginPlay();
    LoadFighter(TEXT("Zombie"));
    TArray<FName> Bones;
    GetMesh()->GetBoneNames(Bones);
    for (FName Bone : Bones)
    {
        FString Flat = Bone.ToString().ToLower().Replace(TEXT("_"), TEXT(""));
        if (Flat.EndsWith(TEXT("righthand")) || Flat.EndsWith(TEXT("handr")))
        {
            HandBone = Bone;
            break;
        }
    }
}

void AKeepZombie::Switch(EKeepZombieState Next, FName Animation, bool bLoop)
{
    HandVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    State = Next;
    ActionStart = GetWorld()->GetTimeSeconds();
    ActionEnd = ActionStart + Pose(Animation, bLoop, true);
    if (Next != EKeepZombieState::Chase)
        GetCharacterMovement()->StopMovementImmediately();
}

void AKeepZombie::ApplyFire(float Damage, bool bDirect)
{
    if (!IsAlive())
        return;
    Health = bDirect ? 0.f : FMath::Max(1.f, Health - Damage);
    if (bDirect)
    {
        Health = 0;
        Switch(EKeepZombieState::Dead, TEXT("FallBack"), false);
        StopForDeath();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetLifeSpan(6.2f);
        if (auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>())
            Game->CountKill();
        return;
    }
    Switch(EKeepZombieState::Stagger, TEXT("Roar"), false);
    ActionEnd = ActionStart + .38f;
    bFrenzy = true;
    SlowUntil = 0.f;
    bRoared = true;
}

void AKeepZombie::PullToward(const FVector& Center, float Radius, float Speed, float DeltaSeconds)
{
    const FVector Delta = Center - GetActorLocation();
    const float Distance = Delta.Size2D();
    if (!IsAlive() || Distance <= 53 || Distance >= Radius)
        return;
    const float Strength = FMath::Square(1.f - Distance / Radius);
    const float Step = FMath::Min(Distance - 53.f, Speed * (.20f + .80f * Strength) * DeltaSeconds);
    AddActorWorldOffset(Delta.GetSafeNormal2D() * Step, true);
    SlowUntil = GetWorld()->GetTimeSeconds() + .20f;
}

void AKeepZombie::MoveHandVolume()
{
    const FVector Base = GetActorLocation() + GetActorForwardVector() * 55;
    const FVector Position = HandBone.IsNone() ? Base : GetMesh()->GetSocketLocation(HandBone);
    HandVolume->SetWorldLocation(Position);
}

void AKeepZombie::OnHandOverlap()
{
    if (bHitThisAttack || !Target || !Target->IsAlive())
        return;
    const FVector Vector = Target->GetActorLocation() - HandVolume->GetComponentLocation();
    const float Reach = HandVolume->GetScaledSphereRadius() + Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
    if (HandVolume->IsOverlappingActor(Target) || (Vector.Size2D() <= Reach && FMath::Abs(Vector.Z) < 80))
    {
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByObjectType(Hit, HandVolume->GetComponentLocation(),
                Target->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
            return;
        bHitThisAttack = true;
        Target->ReceiveStrike(17.f);
    }
}

void AKeepZombie::UpdateAttack(AKeepHero& Hero, float Now)
{
    if (Now >= ActionEnd)
    {
        Switch(EKeepZombieState::Chase, TEXT("Walk"), true);
        return;
    }
    if (Now < AttackImpact - .16f || Now > AttackImpact + .18f)
    {
        HandVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return;
    }
    MoveHandVolume();
    HandVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    OnHandOverlap();
}

void AKeepZombie::Pursue(AKeepHero& Hero, float DeltaSeconds)
{
    const FVector Position = GetActorLocation();
    const FVector Destination = Hero.GetActorLocation();
    const float Now = GetWorld()->GetTimeSeconds();
    const auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>();
    if (Now >= NextRoute && Game && Game->Arena)
    {
        Path = Game->Arena->Route(Position, Destination);
        NextRoute = Now + .29f + .07f * (GetUniqueID() % 5);
    }
    if (Path.Num() > 1 && FVector::Dist2D(Position, Path[0]) <= 80.f)
        Path.RemoveAt(0);
    FVector Direction = ((Path.IsEmpty() ? Destination : Path[0]) - Position).GetSafeNormal2D();
    if (Game)
        for (const AKeepZombie* Other : Game->ZombiesInPlay())
            if (Other && Other != this && Other->IsAlive())
            {
                const FVector Away = Position - Other->GetActorLocation();
                const float Distance = Away.Size2D();
                if (Distance > 1 && Distance < 125)
                    Direction += Away.GetSafeNormal2D() * ((125 - Distance) / 140);
            }
    GetCharacterMovement()->MaxWalkSpeed = Now < SlowUntil ? 108.f : (bFrenzy ? 370.f : 163.f);
    AddMovementInput(Direction.GetSafeNormal2D(), 1.f);
    SetActorRotation(FMath::RInterpTo(GetActorRotation(), Direction.Rotation(), DeltaSeconds, 9.f));
    UpdateLocomotion();
}

void AKeepZombie::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>();
    if (!IsAlive() || !Game || !Game->IsPlaying())
        return;
    if (!IsValid(Target))
        Target = Cast<AKeepHero>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if (!Target || !Target->IsAlive())
        return;
    const FVector Delta = Target->GetActorLocation() - GetActorLocation();
    const float Distance = Delta.Size2D();
    const float Now = GetWorld()->GetTimeSeconds();
    switch (State)
    {
        case EKeepZombieState::Idle:
            if (Distance <= Game->DetectionRadius)
                Switch(EKeepZombieState::Chase, TEXT("Walk"), true);
            break;
        case EKeepZombieState::Attack:
            UpdateAttack(*Target, Now);
            break;
        case EKeepZombieState::Stagger:
        case EKeepZombieState::Roar:
            if (Now >= ActionEnd)
                Switch(EKeepZombieState::Chase, TEXT("Walk"), true);
            break;
        case EKeepZombieState::Chase:
            if (!bFrenzy && Distance > Game->DetectionRadius * 1.13f && Now >= SlowUntil)
            {
                Switch(EKeepZombieState::Idle, TEXT("Idle"), true);
            }
            else if (Distance < 96)
            {
                SetActorRotation(Delta.GetSafeNormal2D().Rotation());
                Switch(EKeepZombieState::Attack, TEXT("HitRight"), false);
                ActionEnd = FMath::Max(ActionEnd, Now + .81f);
                AttackImpact = Now + (ActionEnd - Now) * .53f;
                bHitThisAttack = false;
            }
            else if (!bRoared && Distance < Game->RoarRadius)
            {
                bRoared = true;
                bFrenzy = true;
                SetActorRotation(Delta.GetSafeNormal2D().Rotation());
                Switch(EKeepZombieState::Roar, TEXT("Roar"), false);
                ActionEnd = FMath::Min(ActionEnd, Now + 1.12f);
                Game->PlaySound(TEXT("Roar"), GetActorLocation(), .75f);
            }
            else
                Pursue(*Target, DeltaSeconds);
            break;
        case EKeepZombieState::Dead:
            break;
    }
}
