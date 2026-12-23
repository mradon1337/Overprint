#include "OPUiDraw.h"
#include "OPUi.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"
#include "RenderUtils.h"

namespace OPDraw
{
	void Tri(FTris& T, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Ca, const FLinearColor& Cb, const FLinearColor& Cc)
	{
		FCanvasUVTri& V = T.AddDefaulted_GetRef();
		V.V0_Pos = A; V.V1_Pos = B; V.V2_Pos = C;
		V.V0_UV = V.V1_UV = V.V2_UV = FVector2D::ZeroVector;
		V.V0_Color = Ca; V.V1_Color = Cb; V.V2_Color = Cc;
	}

	void Quad(FTris& T, float X, float Y, float W, float H, const FLinearColor& Tl, const FLinearColor& Tr, const FLinearColor& Br, const FLinearColor& Bl)
	{
		const FVector2D A(X, Y), B(X + W, Y), C(X + W, Y + H), D(X, Y + H);
		Tri(T, A, B, C, Tl, Tr, Br);
		Tri(T, A, C, D, Tl, Br, Bl);
	}

	void VGrad(FTris& T, float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bottom) { Quad(T, X, Y, W, H, Top, Top, Bottom, Bottom); }

	void Poly(FTris& T, const FVector2D* P, int32 N, const FLinearColor& C, float Fringe)
	{
		if (N < 3) return;
		for (int32 i = 1; i + 1 < N; ++i) Tri(T, P[0], P[i], P[i + 1], C, C, C);
		if (Fringe <= 0.f) return;
		FVector2D Mid(0, 0);
		for (int32 i = 0; i < N; ++i) Mid += P[i];
		Mid /= N;
		FLinearColor Z = C; Z.A = 0.f;
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D A = P[i], B = P[(i + 1) % N];
			FVector2D Nr(B.Y - A.Y, A.X - B.X);
			Nr.Normalize();
			if (FVector2D::DotProduct(Nr, (A + B) * 0.5 - Mid) < 0) Nr = -Nr;
			Nr *= Fringe;
			Tri(T, A, B, B + Nr, C, C, Z);
			Tri(T, A, B + Nr, A + Nr, C, Z, Z);
		}
	}

	void Ellipse(FTris& T, const FVector2D& Center, float Rx, float Ry, const FLinearColor& C, int32 Seg)
	{
		TArray<FVector2D, TInlineAllocator<64>> P;
		for (int32 i = 0; i < Seg; ++i)
		{
			const float An = 2.f * PI * i / Seg;
			P.Add(Center + FVector2D(FMath::Cos(An) * Rx, FMath::Sin(An) * Ry));
		}
		Poly(T, P.GetData(), P.Num(), C);
	}

	void Glow(FTris& T, const FVector2D& Center, float Rx, float Ry, const FLinearColor& C, int32 Seg)
	{
		// two rings so that the falloff is soft, not a cone
		FLinearColor Half = C, Z = C; Half.A *= 0.35f; Z.A = 0.f;
		FVector2D In0, Out0;
		for (int32 i = 0; i <= Seg; ++i)
		{
			const float An = 2.f * PI * i / Seg;
			const FVector2D D(FMath::Cos(An) * Rx, FMath::Sin(An) * Ry);
			const FVector2D In = Center + D * 0.5f, Out = Center + D;
			if (i > 0)
			{
				Tri(T, Center, In0, In, C, Half, Half);
				Tri(T, In0, Out0, Out, Half, Z, Z);
				Tri(T, In0, Out, In, Half, Z, Half);
			}
			In0 = In; Out0 = Out;
		}
	}

	void Line(FTris& T, const FVector2D& A, const FVector2D& B, float Th, const FLinearColor& C)
	{
		FVector2D N(B.Y - A.Y, A.X - B.X);
		N.Normalize();
		N *= Th * 0.5f;
		const FVector2D P[4] = { A + N, B + N, B - N, A - N };
		Poly(T, P, 4, C);
	}

	void Panel(FTris& T, float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Top, float Cut, float LineTh)
	{
		X = FMath::RoundToFloat(X); Y = FMath::RoundToFloat(Y); W = FMath::RoundToFloat(W); H = FMath::RoundToFloat(H);
		Cut = FMath::RoundToFloat(FMath::Min3(Cut, W * 0.5f, H * 0.5f));
		const FVector2D P[6] = { FVector2D(X + Cut, Y), FVector2D(X + W, Y), FVector2D(X + W, Y + H - Cut),
			FVector2D(X + W - Cut, Y + H), FVector2D(X, Y + H), FVector2D(X, Y + Cut) };
		Poly(T, P, 6, Fill, 0.f);
		if (Top.A > 0.f && LineTh > 0.f)
		{
			LineTh = FMath::Max(1.f, FMath::RoundToFloat(LineTh));
			VGrad(T, X + Cut, Y, W - Cut, LineTh, Top, Top);
			Line(T, FVector2D(X, Y + Cut), FVector2D(X + Cut, Y), LineTh, Top);
		}
	}

	void Lantern(FTris& T, const FVector2D& Center, float H, const FLinearColor& Body, bool bLit, float GlowAlpha)
	{
		const float Cx = Center.X, Cy = Center.Y;
		const float Bh = H * 0.76f, Rx = H * 0.36f, Ry = Bh * 0.5f;
		const float CapW = Rx * 1.05f, CapH = FMath::Max(1.f, H * 0.10f);
		// barrel: round sides, flat ends
		auto Barrel = [&](float Sx, float Sy, const FLinearColor& C)
		{
			const FVector2D P[8] = { FVector2D(Cx - Sx * 0.6f, Cy - Sy), FVector2D(Cx + Sx * 0.6f, Cy - Sy), FVector2D(Cx + Sx, Cy - Sy * 0.5f), FVector2D(Cx + Sx, Cy + Sy * 0.5f),
				FVector2D(Cx + Sx * 0.6f, Cy + Sy), FVector2D(Cx - Sx * 0.6f, Cy + Sy), FVector2D(Cx - Sx, Cy + Sy * 0.5f), FVector2D(Cx - Sx, Cy - Sy * 0.5f) };
			Poly(T, P, 8, C);
		};
		const FLinearColor Cap = OPUi::Col(96, 74, 56);
		if (bLit)
		{
			if (GlowAlpha > 0.f) Glow(T, Center, H * 0.85f, H * 0.85f, OPUi::A(Body, GlowAlpha));
			Barrel(Rx, Ry, Body);
			const FLinearColor Core = FMath::Lerp(Body, FLinearColor::White, 0.55f);
			Ellipse(T, Center, Rx * 0.45f, Ry * 0.55f, OPUi::A(Core, 0.75f), 14);
			// paper ribs
			for (int32 i = -1; i <= 1; ++i)
				Line(T, FVector2D(Cx - Rx * 0.92f, Cy + i * Ry * 0.5f), FVector2D(Cx + Rx * 0.92f, Cy + i * Ry * 0.5f), FMath::Max(1.f, H * 0.035f), FLinearColor(0.f, 0.f, 0.f, 0.28f));
		}
		else
		{
			Barrel(Rx, Ry, OPUi::Col(214, 200, 255, 0.24f));
			Barrel(Rx - FMath::Max(1.f, H * 0.08f), Ry - FMath::Max(1.f, H * 0.08f), OPUi::Col(20, 16, 46, 0.92f));
		}
		VGrad(T, Cx - CapW * 0.5f, Cy - Ry - CapH * 0.7f, CapW, CapH, Cap, Cap);
		VGrad(T, Cx - CapW * 0.5f, Cy + Ry - CapH * 0.3f, CapW, CapH, Cap, Cap);
		Line(T, FVector2D(Cx, Cy + Ry + CapH * 0.6f), FVector2D(Cx, Cy + H * 0.5f + CapH), FMath::Max(1.f, H * 0.06f), bLit ? OPUi::A(Body, 0.85f) : OPUi::Col(214, 200, 255, 0.22f));
	}

	void Draw(UCanvas* Canvas, const FTris& T)
	{
		if (!Canvas || T.Num() == 0 || !GWhiteTexture) return;
		FCanvasTriangleItem Item(T, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}

	// ------------------------------------------------------------------------------------------------ night town

	namespace
	{
		struct FRoofStyle { FLinearColor Wall, Roof, Rim; float Base, MinH, MaxH, MinW, MaxW, WinSize, WinChance, WinFrom; };

		void Window(FTris& T, float X, float Y, float Ww, float Wh, bool bGlow)
		{
			const FLinearColor C = OPUi::Col(255, 190, 92);
			if (bGlow) Glow(T, FVector2D(X + Ww * 0.5f, Y + Wh * 0.5f), Ww * 2.2f, Wh * 1.9f, OPUi::Col(255, 150, 60, 0.22f), 12);
			VGrad(T, X, Y, Ww, Wh, OPUi::Col(255, 214, 130), C);
			if (Ww > 5.f)
			{
				VGrad(T, X + Ww * 0.5f - 0.75f, Y, 1.5f, Wh, OPUi::Col(70, 40, 40), OPUi::Col(70, 40, 40));
				VGrad(T, X, Y + Wh * 0.42f, Ww, 1.5f, OPUi::Col(70, 40, 40), OPUi::Col(70, 40, 40));
			}
		}

		void Houses(FTris& T, FRandomStream& R, float W, float H, const FRoofStyle& St)
		{
			const float U = H / 1080.f;
			float X = -40.f * U;
			while (X < W)
			{
				const float Bw = R.FRandRange(St.MinW, St.MaxW) * U, Bh = R.FRandRange(St.MinH, St.MaxH) * U;
				const float Top = St.Base * H - Bh, Roof = R.FRandRange(0.16f, 0.34f) * Bw;
				const bool bFlat = R.FRand() < 0.18f;
				VGrad(T, X, Top, Bw, H - Top, St.Wall, FMath::Lerp(St.Wall, OPUi::InkDeep, 0.55f));
				if (bFlat)
				{
					VGrad(T, X - 3 * U, Top - 9 * U, Bw + 6 * U, 9 * U, St.Roof, St.Roof);
					VGrad(T, X - 3 * U, Top - 9 * U, Bw + 6 * U, 2 * U, St.Rim, St.Rim);
				}
				else
				{
					const float Ridge = Bw * R.FRandRange(0.12f, 0.3f);
					const FVector2D P[4] = { FVector2D(X - 8 * U, Top), FVector2D(X + Bw * 0.5f - Ridge, Top - Roof), FVector2D(X + Bw * 0.5f + Ridge, Top - Roof), FVector2D(X + Bw + 8 * U, Top) };
					if (R.FRand() < 0.5f) VGrad(T, X + Bw * R.FRandRange(0.18f, 0.72f), Top - Roof - 14 * U, 12 * U, Roof + 8 * U, St.Wall, St.Wall);
					Poly(T, P, 4, St.Roof);
					Line(T, P[0], P[1], 2.f * U, St.Rim);
					Line(T, P[1], P[2], 2.f * U, St.Rim);
				}
				const float Ws = St.WinSize * U;
				const int32 Cols = FMath::Max(1, (int32)((Bw - Ws) / (Ws * 2.4f))), Rows = FMath::Max(1, (int32)((FMath::Min(Bh, H - Top) - Ws) / (Ws * 2.9f)));
				const float Gx = (Bw - Cols * Ws) / (Cols + 1);
				for (int32 cy = 0; cy < Rows; ++cy)
					for (int32 cx = 0; cx < Cols; ++cx)
						if (R.FRand() < St.WinChance && X + Gx + cx * (Ws + Gx) > St.WinFrom * W) Window(T, X + Gx + cx * (Ws + Gx), Top + Ws * 0.9f + cy * Ws * 2.7f, Ws, Ws * 1.45f, St.WinSize > 9.f);
				X += Bw + R.FRandRange(-6.f, 10.f) * U;
			}
		}

		void Tower(FTris& T, float X, float BaseY, float U, const FLinearColor& Wall, const FLinearColor& Roof, const FLinearColor& Rim, float H)
		{
			const float Bw = 74.f * U, Top = BaseY - 250.f * U;
			VGrad(T, X, Top, Bw, H - Top, Wall, OPUi::InkDeep);
			VGrad(T, X - 7 * U, Top - 8 * U, Bw + 14 * U, 10 * U, Rim, Rim);
			// belfry with a lit arch
			VGrad(T, X + 8 * U, Top - 66 * U, Bw - 16 * U, 58 * U, Wall, Wall);
			Glow(T, FVector2D(X + Bw * 0.5f, Top - 36 * U), 48 * U, 52 * U, OPUi::Col(255, 160, 70, 0.40f));
			Ellipse(T, FVector2D(X + Bw * 0.5f, Top - 42 * U), 13 * U, 13 * U, OPUi::Col(255, 200, 112), 16);
			VGrad(T, X + Bw * 0.5f - 13 * U, Top - 42 * U, 26 * U, 30 * U, OPUi::Col(255, 200, 112), OPUi::Col(255, 176, 84));
			const FVector2D Spire[3] = { FVector2D(X, Top - 66 * U), FVector2D(X + Bw * 0.5f, Top - 150 * U), FVector2D(X + Bw, Top - 66 * U) };
			Poly(T, Spire, 3, Roof);
			Line(T, Spire[0], Spire[1], 2.f * U, Rim);
			Line(T, FVector2D(X + Bw * 0.5f, Top - 150 * U), FVector2D(X + Bw * 0.5f, Top - 172 * U), 2.f * U, Rim);
		}

		/** A hanging string of lanterns between two points. */
		void Garland(FTris& T, const FVector2D& A, const FVector2D& B, float Sag, int32 N, float Size, float U, int32 Phase)
		{
			auto Pt = [&](float F) { return FMath::Lerp(A, B, F) + FVector2D(0, Sag * 4.f * F * (1.f - F)); };
			for (int32 i = 0; i < 40; ++i) Line(T, Pt(i / 40.f), Pt((i + 1) / 40.f), 1.6f * U, OPUi::Col(9, 7, 24));
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D P = Pt((i + 0.5f) / N);
				const FLinearColor C = ((i + Phase) % 3 == 1) ? OPUi::Col(255, 222, 156) : ((i + Phase) % 3 == 2 ? OPUi::Col(255, 138, 66) : OPUi::Amber);
				Line(T, P, P + FVector2D(0, 8 * U), 1.4f * U, OPUi::Col(9, 7, 24));
				Lantern(T, P + FVector2D(0, 8 * U + Size * 0.5f), Size, C, true, 0.30f);
			}
		}

		void Build(FTris& T, float W, float H)
		{
			const float U = H / 1080.f;
			FRandomStream R(20261223);
			// sky
			VGrad(T, 0, 0, W, H * 0.46f, OPUi::Col(11, 9, 34), OPUi::Col(34, 25, 82));
			VGrad(T, 0, H * 0.46f, W, H * 0.28f, OPUi::Col(34, 25, 82), OPUi::Col(96, 50, 112));
			VGrad(T, 0, H * 0.74f, W, H * 0.26f, OPUi::Col(96, 50, 112), OPUi::Col(70, 36, 86));
			Glow(T, FVector2D(W * 0.66f, H * 0.76f), W * 0.55f, H * 0.30f, OPUi::Col(255, 144, 92, 0.30f), 48);
			for (int32 i = 0; i < 260; ++i)
			{
				const float Sz = (R.FRand() < 0.08f ? 2.8f : 1.5f) * U;
				const FLinearColor C = OPUi::Col(232, 226, 255, R.FRandRange(0.18f, 0.75f));
				const float X = R.FRand() * W, Y = FMath::Pow(R.FRand(), 1.4f) * H * 0.58f;
				VGrad(T, X, Y, Sz, Sz, C, C);
			}
			// moon
			const FVector2D Moon(W * 0.73f, H * 0.36f);
			Glow(T, Moon, 270 * U, 270 * U, OPUi::Col(255, 214, 170, 0.26f), 48);
			Ellipse(T, Moon, 96 * U, 96 * U, OPUi::Col(255, 233, 200), 56);
			Ellipse(T, Moon + FVector2D(-28, -20) * U, 22 * U, 20 * U, OPUi::Col(236, 206, 178, 0.55f), 20);
			Ellipse(T, Moon + FVector2D(30, 22) * U, 30 * U, 26 * U, OPUi::Col(236, 206, 178, 0.45f), 24);
			Ellipse(T, Moon + FVector2D(16, -44) * U, 11 * U, 10 * U, OPUi::Col(236, 206, 178, 0.45f), 14);
			// town: three layers, the far one hazy
			Houses(T, R, W, H, { OPUi::Col(74, 48, 112), OPUi::Col(56, 36, 92), OPUi::Col(150, 100, 150, 0.55f), 0.79f, 70, 170, 60, 120, 6.f, 0.14f, 0.f });
			Tower(T, W * 0.60f, H * 0.80f, U, OPUi::Col(50, 34, 90), OPUi::Col(36, 24, 70), OPUi::Col(164, 112, 152, 0.8f), H);
			Houses(T, R, W, H, { OPUi::Col(42, 29, 80), OPUi::Col(27, 19, 56), OPUi::Col(128, 90, 140, 0.65f), 0.89f, 70, 160, 100, 190, 11.f, 0.24f, 0.37f });
			Houses(T, R, W, H, { OPUi::Col(19, 14, 44), OPUi::Col(12, 9, 30), OPUi::Col(96, 72, 118, 0.7f), 1.00f, 60, 130, 170, 300, 17.f, 0.20f, 0.46f });
			// lantern strings in front
			Garland(T, FVector2D(W * 0.36f, -30 * U), FVector2D(W + 40 * U, H * 0.10f), 120 * U, 9, 52 * U, U, 0);
			Garland(T, FVector2D(W * 0.56f, H * 0.56f), FVector2D(W + 40 * U, H * 0.50f), 74 * U, 8, 30 * U, U, 1);
			// darkness at the left edge keeps the menu column calm
			Quad(T, 0, 0, W * 0.46f, H, OPUi::Col(8, 6, 24, 0.80f), OPUi::Col(8, 6, 24, 0.f), OPUi::Col(8, 6, 24, 0.f), OPUi::Col(8, 6, 24, 0.80f));
		}
	}

	void Backdrop(UCanvas* Canvas, float W, float H, float Time)
	{
		static FTris Still;
		static float Cw = 0.f, Ch = 0.f;
		if (W != Cw || H != Ch) { Still.Reset(); Build(Still, W, H); Cw = W; Ch = H; }
		Draw(Canvas, Still);
		// a few sky lanterns drifting up: the picture is alive, the cost stays tiny
		const float U = H / 1080.f;
		FTris T;
		FRandomStream R(7);
		for (int32 i = 0; i < 12; ++i)
		{
			const float X0 = R.FRandRange(0.38f, 0.98f) * W, Speed = R.FRandRange(7.f, 16.f) * U, Size = R.FRandRange(11.f, 26.f) * U, Ph = R.FRand() * 100.f;
			const float Span = H * 0.70f;
			const float Y = H * 0.66f - FMath::Fmod(Time * Speed + R.FRand() * Span, Span);
			const float Fade = FMath::Clamp((H * 0.66f - Y) / (H * 0.12f), 0.f, 1.f) * FMath::Clamp((Y + H * 0.04f) / (H * 0.12f), 0.f, 1.f);
			const float X = X0 + FMath::Sin(Time * 0.25f + Ph) * 18.f * U;
			Lantern(T, FVector2D(X, Y), Size, OPUi::Col(255, 168, 80, 0.92f * Fade), true, 0.22f * Fade);
		}
		Draw(Canvas, T);
	}
}
