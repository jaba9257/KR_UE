#include "KeepGame.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraEmitter.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemFactoryNew.h"
#include "UObject/SavePackage.h"
#endif

bool UKeepAssetTools::CreateNiagaraEffect(const FString& Name, UMaterialInterface* Main, UMaterialInterface* Distortion)
{
#if WITH_EDITOR
    const FString PackageName = TEXT("/Game/Art/FX/") + Name;
    auto* System = LoadObject<UNiagaraSystem>(nullptr, *(PackageName + TEXT(".") + Name), nullptr, LOAD_NoWarn);
    if (System)
        return true;
    auto* Template = LoadObject<UNiagaraEmitter>(nullptr, TEXT(
        "/Niagara/DefaultAssets/Templates/Emitters/SingleLoopingParticle.SingleLoopingParticle"));
    if (!Template || !Main)
        return false;

    UPackage* Package = CreatePackage(*PackageName);
    System = NewObject<UNiagaraSystem>(Package, FName(*Name), RF_Public | RF_Standalone);
    UNiagaraSystemFactoryNew::InitializeSystem(System, true);
    const FGuid HandleId = FNiagaraEditorUtilities::AddEmitterToSystem(*System, *Template,
        Template->GetExposedVersion().VersionGuid, true);
    FNiagaraEmitterHandle* Handle = System->GetEmitterHandles().FindByPredicate(
        [&HandleId](const FNiagaraEmitterHandle& Candidate) { return Candidate.GetId() == HandleId; });
    if (!Handle)
        return false;

    const FVersionedNiagaraEmitter Instance = Handle->GetInstance();
    auto* Data = Instance.GetEmitterData();
    Data->bLocalSpace = true;
    const FName SizeName(TEXT("User.SpriteSize"));
    FNiagaraVariable Size(FNiagaraTypeDefinition::GetVec2Def(), SizeName);
    System->GetExposedParameters().SetParameterValue(FVector2f(92.f, 108.f), Size, true);

    UNiagaraSpriteRendererProperties* Sprite = nullptr;
    for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
        if (auto* Existing = Cast<UNiagaraSpriteRendererProperties>(Renderer))
        {
            Sprite = Existing;
            break;
        }
    if (!Sprite)
    {
        Sprite = NewObject<UNiagaraSpriteRendererProperties>(Instance.Emitter);
        Instance.Emitter->AddRenderer(Sprite, Instance.Version);
    }
    Sprite->Material = Main;
    Sprite->SpriteSizeBinding.SetValue(SizeName, Instance, ENiagaraRendererSourceDataMode::Particles);
    if (Distortion)
    {
        auto* Lens = DuplicateObject<UNiagaraSpriteRendererProperties>(Sprite, Instance.Emitter);
        Lens->Material = Distortion;
        Lens->SortOrderHint = -5;
        Instance.Emitter->AddRenderer(Lens, Instance.Version);
    }
    System->SetFixedBounds(FBox(FVector(-550), FVector(550)));
    System->RequestCompile(false);
    System->WaitForCompilationComplete(false, false);
    FAssetRegistryModule::AssetCreated(System);
    Package->MarkPackageDirty();
    FSavePackageArgs Save;
    Save.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, System,
        *FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()), Save);
#else
    return false;
#endif
}
