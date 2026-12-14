#include "KeepGame.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

#if WITH_EDITOR
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequenceEvaluator.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "Animation/AnimBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "Factories/AnimBlueprintFactory.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

AKeepFighter::AKeepFighter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(35, 88);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetCharacterMovement()->MaxAcceleration = 1850;
    GetCharacterMovement()->BrakingDecelerationWalking = 1850;
    GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AKeepFighter::LoadFighter(const TCHAR* Name)
{
    const FString Folder = FString::Printf(TEXT("/Game/Art/%s"), Name);
    const FString MeshName = FString::Printf(TEXT("SK_%s"), Name);
    const FString BlueprintName = FString::Printf(TEXT("ABP_%s"), Name);
    auto* Model = LoadObject<USkeletalMesh>(nullptr, *(Folder / (MeshName + TEXT(".") + MeshName)));
    if (!Model)
    {
        UE_LOG(LogTemp, Error, TEXT("Ashen Keep: missing %s"), *MeshName);
        return;
    }
    GetMesh()->SetSkeletalMesh(Model);
    const FBoxSphereBounds Bounds = Model->GetImportedBounds();
    const float Scale = 176.f / FMath::Max(1.f, 2 * static_cast<float>(Bounds.BoxExtent.Z));
    GetMesh()->SetRelativeScale3D(FVector(Scale));
    GetMesh()->SetRelativeLocation(FVector(0, 0, -88 - (Bounds.Origin.Z - Bounds.BoxExtent.Z) * Scale));
    GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
    UClass* Blueprint = LoadClass<UAnimInstance>(nullptr,
        *(Folder / (BlueprintName + TEXT(".") + BlueprintName + TEXT("_C"))));
    if (Blueprint)
        GetMesh()->SetAnimInstanceClass(Blueprint);
    else
        GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

    bHeroMesh = FCString::Strcmp(Name, TEXT("Hero")) == 0;
    const TArray<FName> HeroNames = { TEXT("Idle"), TEXT("Running"), TEXT("RunBack"), TEXT("RunLeft"),
                                     TEXT("RunRight"), TEXT("SpellCast"), TEXT("SpellBurst"), TEXT("Death"), TEXT("GotHit") };
    const TArray<FName> ZombieNames = { TEXT("Idle"), TEXT("Walk"), TEXT("Running"), TEXT("Roar"),
                                       TEXT("HitRight"), TEXT("FallBack"), TEXT("FallForward") };
    for (const FName Key : bHeroMesh ? HeroNames : ZombieNames)
    {
        const FString AssetName = FString::Printf(TEXT("%s_Anim_%s_%s"), Name, Name, *Key.ToString());
        if (auto* Animation = LoadObject<UAnimSequence>(nullptr, *(Folder / (AssetName + TEXT(".") + AssetName))))
            Clips.Add(Key, Animation);
    }
    UE_LOG(LogTemp, Display, TEXT("Ashen Keep: %s ready, %d gameplay clips, Animation Blueprint %s"),
        Name, Clips.Num(), Blueprint ? TEXT("active") : TEXT("missing"));
    Pose(TEXT("Idle"), true);
}

float AKeepFighter::Pose(FName Name, bool bLoop, bool bRestart)
{
    UAnimSequence* Next = Clips.FindRef(Name);
    if (!Next)
        return .75f;
    if (Next != CurrentClip || bRestart)
    {
        LastClip = CurrentClip ? CurrentClip.Get() : Next;
        LastTime = CurrentTime;
        CurrentClip = Next;
        CurrentTime = 0;
        BlendTime = 0;
        bLoopClip = bLoop;
        if (!Cast<UKeepAnimInstance>(GetMesh()->GetAnimInstance()))
            GetMesh()->PlayAnimation(Next, bLoop);
    }
    return Next->GetPlayLength();
}

void AKeepFighter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!CurrentClip)
        return;
    CurrentTime += DeltaSeconds;
    const float Length = FMath::Max(.001f, CurrentClip->GetPlayLength());
    if (bLoopClip)
        CurrentTime = FMath::Fmod(CurrentTime, Length);
    else
        CurrentTime = FMath::Min(CurrentTime, Length - .001f);
    if (auto* Anim = Cast<UKeepAnimInstance>(GetMesh()->GetAnimInstance()))
    {
        BlendTime = FMath::Min(.15f, BlendTime + DeltaSeconds);
        Anim->Clip = CurrentClip;
        Anim->ClipTime = CurrentTime;
        Anim->PreviousClip = LastClip;
        Anim->PreviousTime = LastTime;
        Anim->Blend = FMath::SmoothStep(0.f, .15f, BlendTime);
    }
}

void AKeepFighter::UpdateLocomotion()
{
    const FVector Local = GetActorRotation().UnrotateVector(GetVelocity());
    if (Local.Size2D() < 20)
    {
        Pose(TEXT("Idle"), true);
        return;
    }
    if (!bHeroMesh)
    {
        Pose(Local.Size2D() > 235 ? TEXT("Running") : TEXT("Walk"), true);
        return;
    }
    if (FMath::Abs(Local.Y) > FMath::Abs(Local.X))
        Pose(Local.Y > 0 ? TEXT("RunRight") : TEXT("RunLeft"), true);
    else
        Pose(Local.X > 0 ? TEXT("Running") : TEXT("RunBack"), true);
}

void AKeepFighter::StopForDeath()
{
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

bool UKeepAssetTools::CreateAnimationBlueprint(USkeletalMesh* Mesh, const FString& PackageName)
{
#if WITH_EDITOR
    const FString Name = FPackageName::GetLongPackageAssetName(PackageName);
    if (LoadObject<UAnimBlueprint>(nullptr, *(PackageName + TEXT(".") + Name)))
        return true;
    UPackage* Package = CreatePackage(*PackageName);
    auto* Factory = NewObject<UAnimBlueprintFactory>();
    Factory->ParentClass = UKeepAnimInstance::StaticClass();
    Factory->TargetSkeleton = Mesh->GetSkeleton();
    auto* Blueprint = Cast<UAnimBlueprint>(Factory->FactoryCreateNew(UAnimBlueprint::StaticClass(), Package,
        FName(*Name), RF_Public | RF_Standalone, nullptr, GWarn));
    if (!Blueprint)
        return false;

    TArray<UEdGraph*> Graphs;
    Blueprint->GetAllGraphs(Graphs);
    UAnimGraphNode_Root* Root = nullptr;
    for (UEdGraph* Graph : Graphs)
        for (UEdGraphNode* Node : Graph->Nodes)
            if (auto* Candidate = Cast<UAnimGraphNode_Root>(Node))
                Root = Candidate;
    if (!Root)
        return false;

    UEdGraph& Graph = *Root->GetGraph();
    Root->NodePosX = 560;
    auto Connect = [&Graph](UEdGraphPin* A, UEdGraphPin* B)
    {
        if (!A || !B || !Graph.GetSchema()->TryCreateConnection(A, B))
            UE_LOG(LogTemp, Error, TEXT("Ashen Keep: cannot connect Animation Blueprint pins %s -> %s"),
                   A ? *A->PinName.ToString() : TEXT("(null)"), B ? *B->PinName.ToString() : TEXT("(null)"));
    };
    auto Read = [&Graph](FName Property, int32 X, int32 Y)
    {
        FGraphNodeCreator<UK2Node_VariableGet> Creator(Graph);
        auto* Node = Creator.CreateNode();
        Node->VariableReference.SetSelfMember(Property);
        Node->NodePosX = X;
        Node->NodePosY = Y;
        Creator.Finalize();
        return Node->FindPin(Property, EGPD_Output);
    };
    auto Evaluator = [&Graph, &Connect, &Read](FName Sequence, FName Time, int32 Y)
    {
        FGraphNodeCreator<UAnimGraphNode_SequenceEvaluator> Creator(Graph);
        auto* Node = Creator.CreateNode();
        Node->NodePosX = -160;
        Node->NodePosY = Y;
        Creator.Finalize();
        for (auto& Pin : Node->ShowPinForProperties)
            if (Pin.PropertyName == TEXT("Sequence"))
                Pin.bShowPin = true;
        Node->ReconstructNode();
        Connect(Read(Sequence, -450, Y), Node->FindPin(TEXT("Sequence"), EGPD_Input));
        Connect(Read(Time, -450, Y + 70), Node->FindPin(TEXT("ExplicitTime"), EGPD_Input));
        for (UEdGraphPin* Pin : Node->Pins)
            if (Pin->Direction == EGPD_Output)
                return Pin;
        return static_cast<UEdGraphPin*>(nullptr);
    };

    FGraphNodeCreator<UAnimGraphNode_TwoWayBlend> Creator(Graph);
    auto* Mixer = Creator.CreateNode();
    Mixer->NodePosX = 220;
    Creator.Finalize();
    Connect(Evaluator(TEXT("PreviousClip"), TEXT("PreviousTime"), -120), Mixer->FindPin(TEXT("A")));
    Connect(Evaluator(TEXT("Clip"), TEXT("ClipTime"), 105), Mixer->FindPin(TEXT("B")));
    Connect(Read(TEXT("Blend"), -30, 340), Mixer->FindPin(TEXT("Alpha")));
    for (UEdGraphPin* Pin : Mixer->Pins)
        if (Pin->Direction == EGPD_Output)
        {
            Connect(Pin, Root->Pins[0]);
            break;
        }
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    FAssetRegistryModule::AssetCreated(Blueprint);
    Package->MarkPackageDirty();
    FSavePackageArgs Save;
    Save.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    return Blueprint->Status != BS_Error && UPackage::SavePackage(Package, Blueprint, *Filename, Save);
#else
    return false;
#endif
}
