#include "Runtime/PlayroomGame.h"
#include "Core/ItemIcon.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
UTexture2D* HudTexture(int32 Size, TConstArrayView64<uint8> Pixels)
{
    UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_R8G8B8A8, NAME_None, Pixels);
    if (Texture)
    {
        Texture->SRGB = true;
        Texture->NeverStream = true;
        Texture->Filter = TF_Bilinear;
        Texture->AddressX = Texture->AddressY = TA_Clamp;
        Texture->UpdateResource();
    }
    return Texture;
}

// One antialiased corner mask per physical radius. Its central row and
// column can stretch independently without blurring the curved perimeter.
UTexture2D* RoundMask(int32 Radius)
{
    const int32 Side = 2 * Radius + 1;
    TArray64<uint8> Pixels;
    Pixels.Init(255, 4 * Side * Side);
    for (int32 Y = 0; Y < Side; ++Y)
    {
        for (int32 X = 0; X < Side; ++X)
        {
            const float DX = FMath::Max(0.f, FMath::Abs(X - Radius) - .5f);
            const float DY = FMath::Max(0.f, FMath::Abs(Y - Radius) - .5f);
            const float Coverage = FMath::Clamp(Radius + .5f - FMath::Sqrt(DX * DX + DY * DY), 0.f, 1.f);
            Pixels[4 * (Y * Side + X) + 3] = uint8(FMath::RoundToInt(255.f * Coverage));
        }
    }
    return HudTexture(Side, Pixels);
}
}

void APlayroomHUD::DrawHUD()
{
    Super::DrawHUD();
    const APlayroomPawn* Pawn = PlayerOwner ? Cast<APlayroomPawn>(PlayerOwner->GetPawn()) : nullptr;
    if (!Canvas || !Pawn || !FSlateApplication::IsInitialized() || Canvas->SizeX <= 0 || Canvas->SizeY <= 0)
    {
        return;
    }
    const double Scale = play::hudScale(Canvas->SizeX, Canvas->SizeY);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    for (const auto& Item : Pawn->GetPlayroomFrame().hud)
    {
        const uint32 RGB = Item.color;
        FLinearColor Color = FLinearColor::FromSRGBColor(FColor(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB)));
        Color.A = float(Item.opacity);
        int32 X = FMath::RoundToInt(Item.x * Scale), Y = FMath::RoundToInt(Item.y * Scale);
        const int32 W = FMath::Max(1, FMath::RoundToInt((Item.x + Item.w) * Scale) - X);
        const int32 H = FMath::Max(1, FMath::RoundToInt((Item.y + Item.h) * Scale) - Y);
        if (Item.icon)
        {
            // Cache the miniature, not a screenshot of the whole card. The
            // common HUD and tote sizes can share the same catalogue entry.
            const int32 Size = W <= 128 ? 128 : W <= 192 ? 192 : W <= 288 ? 288 : 416;
            const FString Key = FString::Printf(TEXT("%s:%d"), UTF8_TO_TCHAR(Item.icon->key.c_str()), Size);
            auto& Texture = Icons.FindOrAdd(Key);
            if (!Texture)
            {
                const auto Icon = play::renderItemIcon(Item.icon->key, Item.icon->shapes, Size);
                Texture = HudTexture(Icon.size, {Icon.rgba.data(), int64(Icon.rgba.size())});
            }
            if (Texture)
            {
                DrawTexture(Texture, X, Y, W, H, 0, 0, 1, 1, Color, BLEND_Translucent);
            }
        }
        else if (!Item.text.empty())
        {
            // Rasterize at the requested size. Scaling a small UFont canvas
            // item magnifies the same low-resolution glyphs at 1440p and 4K.
            const FString Text = UTF8_TO_TCHAR(Item.text.c_str());
            // Canvas requires a UFont-backed Slate descriptor, even for
            // the engine's runtime-cached default typeface.
            FSlateFontInfo Font(UEngine::GetMediumFont(), FMath::Max(1, FMath::RoundToInt(H * .615f)),
                                Item.bold ? TEXT("Bold") : TEXT("Regular"));
            FVector2D Bounds = Measure->Measure(Text, Font);
            if (Bounds.X > W || Bounds.Y > H + 1)
            {
                const double Ratio = FMath::Min(W / FMath::Max(1., Bounds.X), H / FMath::Max(1., Bounds.Y));
                Font.Size = FMath::Max(1, FMath::FloorToInt(Font.Size * Ratio));
                Bounds = Measure->Measure(Text, Font);
            }
            if (Item.align == play::TextAlign::Center)
            {
                X += FMath::RoundToInt((W - Bounds.X) / 2.);
            }
            else if (Item.align == play::TextAlign::Right)
            {
                X += FMath::RoundToInt(W - Bounds.X);
            }
            Y += FMath::RoundToInt((H - Bounds.Y) / 2.);
            FCanvasTextStringViewItem Label(FVector2D(X, Y), FStringView(Text), Font, Color);
            Canvas->DrawItem(Label);
        }
        else
        {
            const int32 R = FMath::Min(FMath::RoundToInt(Item.radius * Scale), FMath::Min(W, H) / 2);
            if (R < 1)
            {
                DrawRect(Color, X, Y, W, H);
                continue;
            }
            auto& Mask = Corners.FindOrAdd(R);
            if (!Mask)
            {
                Mask = RoundMask(R);
            }
            const int32 Left[] = {X, X + R, X + W - R, X + W};
            const int32 Top[] = {Y, Y + R, Y + H - R, Y + H};
            const float Cut = float(R) / (R * 2 + 1);
            const float UV[] = {0.f, Cut, 1.f - Cut, 1.f};
            for (int32 I = 0; I < 3; ++I)
            {
                for (int32 J = 0; J < 3; ++J)
                {
                    const int32 DX = Left[I + 1] - Left[I], DY = Top[J + 1] - Top[J];
                    if (DX > 0 && DY > 0)
                    {
                        DrawTexture(Mask, Left[I], Top[J], DX, DY, UV[I], UV[J], UV[I + 1] - UV[I],
                                    UV[J + 1] - UV[J], Color, BLEND_Translucent);
                    }
                }
            }
        }
    }
}
