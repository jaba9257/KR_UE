#include "KeepGame.h"

#include "Brushes/SlateColorBrush.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor Accent(.97f, .60f, .32f);
    const FLinearColor Gravity(.68f, .59f, .99f);
    const FLinearColor Paper(.95f, .91f, .85f);
    const FLinearColor Muted(.62f, .67f, .73f);
    const FSlateColorBrush BorderBrush(FLinearColor::White);
    const FProgressBarStyle HealthStyle = FProgressBarStyle()
        .SetBackgroundImage(FSlateColorBrush(FLinearColor(.08f,.09f,.11f,.95f)))
        .SetFillImage(FSlateColorBrush(FLinearColor::White));

    FSlateFontInfo Font(int32 Size, bool bBold = false, int32 Spacing = 0)
    {
        auto Result = FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
        Result.LetterSpacing = Spacing;
        return Result;
    }

    TSharedRef<STextBlock> Text(const TCHAR* Value, int32 Size, const FLinearColor& Color,
                               bool bBold = false, int32 Spacing = 0)
    {
        return SNew(STextBlock)
            .Text(FText::FromString(Value)).Font(Font(Size, bBold, Spacing)).ColorAndOpacity(Color);
    }

    const FButtonStyle& ButtonStyle()
    {
        static const FButtonStyle Style = FButtonStyle()
            .SetNormal(FSlateColorBrush(FLinearColor(.058f, .072f, .089f)))
            .SetHovered(FSlateColorBrush(FLinearColor(.18f, .16f, .15f)))
            .SetPressed(FSlateColorBrush(FLinearColor(.28f, .21f, .15f)))
            .SetNormalPadding(FMargin(15, 8))
            .SetPressedPadding(FMargin(15, 9, 15, 7));
        return Style;
    }

    TSharedRef<SWidget> Button(const TCHAR* Label, const FLinearColor& Color, const FOnClicked& Action)
    {
        return SNew(SBox).HeightOverride(52)
        [
            SNew(SButton).ButtonStyle(&ButtonStyle()).HAlign(HAlign_Fill).VAlign(VAlign_Center).OnClicked(Action)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Label, 17, Color, true)]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("›"), 21, Accent)]
            ]
        ];
    }

    TSharedRef<SWidget> Rule(const FLinearColor Color, float Width, float Height)
    {
        return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
            [SNew(SColorBlock).Color(Color).ShowBackgroundForAlpha(false)];
    }

    FString Clock(float Seconds)
    {
        const int32 Whole = FMath::FloorToInt(Seconds);
        return FString::Printf(TEXT("%02d:%02d"), Whole / 60, Whole % 60);
    }

    TSharedRef<SWidget> SpellStatus(AKeepController& Owner, bool bSingularity)
    {
        const auto Color = bSingularity ? Gravity : Accent;
        return SNew(SBorder)
            .BorderImage(&BorderBrush).BorderBackgroundColor(FLinearColor(.019f, .025f, .035f, .85f))
            .Padding(FMargin(13, 9))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0).VAlign(VAlign_Center)
                    [Text(bSingularity ? TEXT("ПКМ") : TEXT("ЛКМ"), 12, Color, true)]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()[Text(bSingularity ? TEXT("Чёрная дыра") : TEXT("Огненный шар"), 15, Paper, true)]
                    + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 0)
                    [
                        SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Muted)
                        .Text_Lambda([&Owner, bSingularity]()
                        {
                            const auto* Mage = Cast<AKeepHero>(Owner.GetPawn());
                            const float Time = Mage ? Mage->SpellRemaining(bSingularity) : 0;
                            return FText::FromString(Time > 0 ? FString::Printf(TEXT("%.1f с"), Time) : TEXT("Готово"));
                        })
                    ]
                ]
            ];
    }

    TSharedRef<SWidget> Hud(AKeepController& Owner)
    {
        return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SOverlay)
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Rule(FLinearColor(.92f,.90f,.84f,.90f), 19, 2)]
            + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Rule(FLinearColor(.92f,.90f,.84f,.90f), 2, 19)]
        ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(30,27)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()[Text(TEXT("ЗДОРОВЬЕ"), 11, Paper, true, 210)]
            + SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)
            [
                SNew(SBox).WidthOverride(208).HeightOverride(6)
                [
                    SNew(SProgressBar).Style(&HealthStyle).FillColorAndOpacity(FLinearColor(.94f,.33f,.23f))
                    .Percent_Lambda([&Owner]() -> TOptional<float>
                    {
                        if (auto* Mage = Cast<AKeepHero>(Owner.GetPawn()))
                            return Mage->Health / 100.f;
                        return 0.f;
                    })
                ]
            ]
        ]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(30,27)
        [
            SNew(STextBlock).Font(Font(17, true)).ColorAndOpacity(Paper)
            .Text_Lambda([&Owner]()
            {
                if (auto* Game = Owner.GetWorld()->GetAuthGameMode<AKeepGameMode>())
                    return FText::FromString(FString::Printf(TEXT("Волна %d   /   Побеждено %d   /   %s"),
                        Game->Wave, Game->Kills, *Clock(Game->SurvivalSeconds)));
                return FText::GetEmpty();
            })
        ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(30,27)
            [Text(TEXT("WASD  Движение    Esc  Пауза"), 12, Paper)]
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(30,27)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)[SpellStatus(Owner, false)]
            + SHorizontalBox::Slot().AutoWidth()[SpellStatus(Owner, true)]
        ];
    }

    TSharedRef<SWidget> SoundRow(AKeepController& Owner, int32 Channel, const TCHAR* Label)
    {
        auto* Session = Owner.GetGameInstance<UKeepSession>();
        return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0,0,0,4)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1)[Text(Label, 15, Paper)]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Accent)
                .Text_Lambda([Session, Channel]()
                {
                    return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Session->Volume(Channel) * 100)));
                })
            ]
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(SSlider).SliderBarColor(Muted).SliderHandleColor(Accent)
            .Value_Lambda([Session, Channel]() { return Session->Volume(Channel); })
            .OnValueChanged_Lambda([&Owner, Session, Channel](float Value)
            {
                Session->SetVolume(Channel, Value);
                Owner.UpdateSound();
            })
        ];
    }

    TSharedRef<SWidget> Menu(AKeepController& Owner, EKeepScreen Screen)
    {
        auto Items = SNew(SVerticalBox);
        auto Add = [&Items, &Owner](const TCHAR* Label, void (AKeepController::*Action)(), bool bPrimary = false)
        {
            Items->AddSlot().AutoHeight().Padding(0,0,0,6)
                [Button(Label, bPrimary ? Accent : Paper, FOnClicked::CreateLambda([&Owner, Action]()
                {
                    (Owner.*Action)();
                    return FReply::Handled();
                }))];
        };
        const TCHAR* Title = nullptr;
        const TCHAR* Subtitle = nullptr;
        if (Screen == EKeepScreen::Menu)
        {
            Add(TEXT("Играть"), &AKeepController::StartRun, true);
            Add(TEXT("Настройки звука"), &AKeepController::OpenSound);
            Add(TEXT("Выйти"), &AKeepController::ExitGame);
        }
        else if (Screen == EKeepScreen::Pause)
        {
            Title = TEXT("Пауза");
            Subtitle = TEXT("Забег приостановлен");
            Add(TEXT("Продолжить"), &AKeepController::TogglePause, true);
            Add(TEXT("Настройки звука"), &AKeepController::OpenSound);
            Add(TEXT("В главное меню"), &AKeepController::OpenMenu);
        }
        else if (Screen == EKeepScreen::Sound)
        {
            Title = TEXT("Звук");
            Subtitle = TEXT("Громкость игры");
            Items->AddSlot().AutoHeight().Padding(0,0,0,15)[SoundRow(Owner, 0, TEXT("Общая"))];
            Items->AddSlot().AutoHeight().Padding(0,0,0,15)[SoundRow(Owner, 1, TEXT("Эффекты"))];
            Items->AddSlot().AutoHeight().Padding(0,0,0,21)[SoundRow(Owner, 2, TEXT("Окружение"))];
            Add(TEXT("Назад"), &AKeepController::BackFromSound, true);
        }
        else
        {
            Title = TEXT("Маг пал");
            Subtitle = TEXT("Конец забега");
            if (auto* Game = Owner.GetWorld()->GetAuthGameMode<AKeepGameMode>())
            {
                const FString Score = FString::Printf(TEXT("Время  %s      Побеждено  %d"),
                    *Clock(Game->SurvivalSeconds), Game->Kills);
                Items->AddSlot().AutoHeight().Padding(0,0,0,20)[Text(*Score, 17, Paper, true)];
            }
            Add(TEXT("Начать заново"), &AKeepController::StartRun, true);
            Add(TEXT("В главное меню"), &AKeepController::OpenMenu);
        }

        auto Panel = SNew(SVerticalBox);
        if (Title)
        {
            Panel->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,14)[Rule(Accent, 54, 2)];
            Panel->AddSlot().AutoHeight()[Text(Title, 37, Paper, true)];
            Panel->AddSlot().AutoHeight().Padding(0,3,0,27)[Text(Subtitle, 15, Muted)];
        }
        Panel->AddSlot().AutoHeight()[Items];

        return SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SColorBlock).Color(FLinearColor(.005f, .008f, .015f, .32f)).ShowBackgroundForAlpha(false)
        ]
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(55,25)
        [
            SNew(SBox).WidthOverride(415)
            [
                SNew(SBorder).BorderImage(&BorderBrush).BorderBackgroundColor(FLinearColor(.012f,.018f,.027f,.96f))
                .Padding(FMargin(32,34))
                [Panel]
            ]
        ];
    }
}

AKeepController::AKeepController()
{
    bShowMouseCursor = false;
}

void AKeepController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("PauseGame"), IE_Pressed, this, &AKeepController::TogglePause).bExecuteWhenPaused = true;
}

void AKeepController::Show(EKeepScreen NewScreen)
{
    Screen = NewScreen;
    if (auto* Viewport = GetWorld()->GetGameViewport())
    {
        if (Overlay)
            Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
        Overlay = NewScreen == EKeepScreen::Playing ? Hud(*this) : Menu(*this, NewScreen);
        Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 15);
    }
    bShowMouseCursor = NewScreen != EKeepScreen::Playing;
    if (bShowMouseCursor)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        SetInputMode(Mode);
    }
    else
    {
        SetInputMode(FInputModeGameOnly());
    }
}

void AKeepController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Overlay && GetWorld() && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();
    Super::EndPlay(Reason);
}

void AKeepController::StartRun()
{
    GetGameInstance<UKeepSession>()->bStartPlaying = true;
    UGameplayStatics::SetGamePaused(this, false);
    UGameplayStatics::OpenLevel(this, TEXT("Keep"));
}

void AKeepController::OpenMenu()
{
    GetGameInstance<UKeepSession>()->bStartPlaying = false;
    UGameplayStatics::SetGamePaused(this, false);
    UGameplayStatics::OpenLevel(this, TEXT("Keep"));
}

void AKeepController::ExitGame()
{
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void AKeepController::OpenSound()
{
    PreviousScreen = Screen;
    Show(EKeepScreen::Sound);
}

void AKeepController::BackFromSound()
{
    Show(PreviousScreen);
}

void AKeepController::TogglePause()
{
    if (Screen == EKeepScreen::Sound)
        BackFromSound();
    else if (Screen == EKeepScreen::Pause)
    {
        UGameplayStatics::SetGamePaused(this, false);
        Show(EKeepScreen::Playing);
    }
    else if (Screen == EKeepScreen::Playing)
    {
        if (const auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>(); Game && !Game->bRunOver)
        {
            UGameplayStatics::SetGamePaused(this, true);
            Show(EKeepScreen::Pause);
        }
    }
}

void AKeepController::UpdateSound()
{
    if (auto* Game = GetWorld()->GetAuthGameMode<AKeepGameMode>())
        Game->UpdateAmbience();
}
