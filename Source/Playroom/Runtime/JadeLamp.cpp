#include "Runtime/JadeLamp.h"
#include "ProceduralMeshComponent.h"
#include <initializer_list>

namespace
{
constexpr double Tau = 6.283185307179586;
constexpr double BulbHeight = 34.15;
const FVector Up(0, 0, 1);

struct FFinish
{
    FLinearColor Color;
    double Glow, Metal;

    FFinish(uint32 RGB, double InGlow = 0, double InMetal = .55)
        : Color(FLinearColor::FromSRGBColor(FColor(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB)))),
          Glow(InGlow), Metal(InMetal) {}
};

const FFinish Bronze(0x573d2b), Brass(0x996939), Lead(0x32241e, 0, .35), Gold(0xe4b065);
const FFinish Bulb(0xffdda3, 3.8, 0);

FVector Radial(double Angle)
{
    return {FMath::Cos(Angle), FMath::Sin(Angle), 0};
}

// Rings run counterclockwise around a profile or wire. UV0 stores emitted
// intensity and metallic weight. Vertex alpha controls the glass opacity.
struct FFixture
{
    TArray<FVector> Positions, Normals;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colors;
    TArray<int32> Triangles;

    void Point(FVector Position, FVector Normal, FFinish Finish)
    {
        Positions.Add(Position);
        Normals.Add(Normal);
        UV.Emplace(Finish.Glow, Finish.Metal);
        Colors.Add(Finish.Color);
    }

    void JoinRows(int32 Count, bool bWrap = true)
    {
        const int32 First = Positions.Num() - 2 * Count;
        for (int32 J = 0; J < Count - (bWrap ? 0 : 1); ++J)
        {
            const int32 A = First + J, B = First + (J + 1) % Count;
            Triangles.Append({A, A + Count, B, B, A + Count, B + Count});
        }
    }

    // Turn a profile given as pairs of radius and height about a local axis.
    void Turn(FFinish Finish, std::initializer_list<FVector2D> Profile,
              FVector Origin = FVector::ZeroVector, FVector Axis = Up, int32 Steps = 48)
    {
        FVector X, Y;
        Axis.FindBestAxisVectors(X, Y);
        Y = Axis ^ X;
        for (auto P = Profile.begin(); P != Profile.end(); ++P)
        {
            const auto Delta = (P + 1 == Profile.end() ? *P : *(P + 1)) - (P == Profile.begin() ? *P : *(P - 1));
            for (int32 J = 0; J < Steps; ++J)
            {
                const double Angle = Tau * J / Steps;
                const FVector R = X * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
                Point(Origin + R * P->X + Axis * P->Y, (R * Delta.Y - Axis * Delta.X).GetSafeNormal(), Finish);
            }
            if (P != Profile.begin())
            {
                JoinRows(Steps);
            }
        }
    }

    // Sweep round wire along an arbitrary curve, transporting the radial
    // basis along it so that a pull link stays smooth as the tangent turns.
    template<class Path>
    void Wire(FFinish Finish, double Radius, int32 Segments, Path At, int32 Sides = 6)
    {
        FVector X, Y;
        for (int32 I = 0; I <= Segments; ++I)
        {
            const double T = double(I) / Segments;
            const FVector Centre = At(T);
            const FVector Axis = (At(FMath::Min(1., T + .001)) - At(FMath::Max(0., T - .001))).GetSafeNormal();
            if (!I)
            {
                Axis.FindBestAxisVectors(X, Y);
            }
            else
            {
                X = (X - Axis * (X | Axis)).GetSafeNormal();
            }
            Y = Axis ^ X;
            for (int32 J = 0; J < Sides; ++J)
            {
                const double Angle = Tau * J / Sides;
                const FVector N = X * FMath::Cos(Angle) + Y * FMath::Sin(Angle);
                Point(Centre + N * Radius, N, Finish);
            }
            if (I)
            {
                JoinRows(Sides);
            }
        }
    }

    void Base()
    {
        Turn(Bronze, {{.01,0},{10.2,0},{10.4,.18},{10.4,1.5},{10.2,1.9},{9.8,2},{9.5,2.6},
                      {8.9,3},{8,3.35},{7.5,3.8},{7.2,4.45},{6.35,4.65},{5,4.95},{4.1,5.6},
                      {3.5,6.4},{3.2,7.6},{3.2,8.25},{2.2,8.8},{1.85,9.3},{2.4,10.4},
                      {2.6,11.1},{2.42,11.9},{1.8,12.65},{1.6,13.5},{1.24,18},{1.25,22.3},
                      {1.72,23.2},{1.55,24},{1.56,25.6},{2.05,26.5},{2.05,28.65},{1.52,29.15},
                      {.94,29.4},{.94,47.5}});
        for (const auto& Ring : {FVector2D(10.34,1.65), {9.42,2.6}, {7.23,4.4}, {3.18,7.7},
                                  {3.12,8.2}, {1.9,9.3}, {1.83,12.64}, {1.74,23.2}, {2.08,26.6}, {2.04,28.6}})
        {
            Wire(Brass, .12, 64, [&](double T) { return Radial(Tau * T) * Ring.X + Up * Ring.Y; });
        }
        for (int32 I = 0; I < 12; ++I)
        {
            const FVector N = Radial(Tau * I / 12);
            Wire(Brass, .095, 12, [&](double T) {
                return N * (3.28 + 2.0 * FMath::Square(1. - T)) + Up * (4.94 + 2.76 * T);
            });
            Wire(Bronze, .09, 10, [&](double T) {
                return N * (1.19 + .4 * FMath::Square(1. - T)) + Up * (13.52 + 8.6 * T);
            });
        }
    }

    void Shade(FFixture& Panes)
    {
        // Eight curved panes, with a pointed arch and two smaller lights
        // below a branching leaf. All of the solder follows the glass.
        constexpr int32 Panels = 8, Columns = 40, Rows = 36;
        for (int32 Panel = 0; Panel < Panels; ++Panel)
        {
            const double Angle = (Panel + .5) * Tau / Panels;
            const FVector A = Radial(Angle), B = Radial(Angle + Tau / Panels);
            auto Pane = [&](double U, double V) {
                const double Arc = .31 + 1.19 * V;
                const FVector Chord = A * (1 - U) + B * U;
                return Chord * (21 * FMath::Cos(Arc)) + Up * (35.4 + 17.4 * (FMath::Sin(Arc) - .305));
            };
            for (int32 I = 0; I <= Rows; ++I)
            {
                const double V = double(I) / Rows;
                const FVector Normal = ((B - A) ^ (Pane(.5, V + .001) - Pane(.5, V - .001))).GetSafeNormal();
                for (int32 J = 0; J <= Columns; ++J)
                {
                    const double U = double(J) / Columns;
                    const FVector P = Pane(U, V);
                    const double Grain = FMath::PerlinNoise3D(P * .56) + .52 * FMath::PerlinNoise3D(P * 1.85);
                    const double Vein = FMath::Clamp(.18 + .69 * V + .53 * Grain + (Panel % 2) * .07, 0., 1.);
                    // The two bulbs diffuse through the lower glass. The darker
                    // veins and the leaded margins transmit less light.
                    const FVector ToBulb(FMath::Abs(P.X) - 11.75, P.Y, P.Z - BulbHeight);
                    const double Diffuse = FMath::Exp(-ToBulb.SizeSquared() / 96.);
                    FFinish Glass(0x74aa3f, .31 - .19 * V + .63 * Diffuse, .03);
                    Glass.Color = FMath::Lerp(Glass.Color, FFinish(0x173c2a).Color, float(Vein));
                    // Dark olive glass in the lancets contrasts with the thin brass edging.
                    const double D = FMath::Abs(U - .5);
                    const double Arch = D < .198 ? .284 * FMath::Sqrt(1 - D / .198)
                                                : .185 * FMath::Sqrt(FMath::Max(0., 1 - FMath::Abs(D - .333) / .135));
                    if (V < Arch)
                    {
                        Glass.Color *= .44f;
                    }
                    if (V < .035 || U < .025 || U > .975)
                    {
                        Glass.Color *= .62f;
                    }
                    Glass.Color.A = float(.72 + .20 * Vein + (V < Arch ? .05 : 0.));
                    Panes.Point(P, Normal, Glass);
                }
                if (I)
                {
                    Panes.JoinRows(Columns + 1, false);
                }
            }
            Wire(Bronze, .29, 28, [&](double T) { return Pane(0, T); }, 9);
            Wire(Brass, .064, 28, [&](double T) { return Pane(.017, T); });
            Wire(Bronze, .42, 4, [&](double T) { return Pane(T, 0); }, 10);
            Wire(Brass, .085, 4, [&](double T) { return Pane(T, .022); });
            for (double Side : {-1., 1.})
            {
                for (int32 K = 0; K < 3; ++K)
                {
                    const double Centre = .5 + (K - 1) * .333;
                    const double Rise = K == 1 ? .284 : .185;
                    const double Half = K == 1 ? .198 : .135;
                    Wire(Lead, .145, 14, [&](double T) {
                        return Pane(Centre + Side * Half * (1. - T * T), Rise * T);
                    });
                    Wire(Brass, .069, 14, [&](double T) {
                        return Pane(Centre + Side * (Half - .014) * (1. - T * T), (Rise - .015) * T);
                    });
                    Wire(Lead, .103, 12, [&](double T) {
                        return Pane(Centre + Side * Half * (1. - T * T), Rise * .54 * T);
                    });
                }
                Wire(Lead, .083, 22, [&](double T) {
                    return Pane(.5 + Side * .5 * T, .284 + .34 * T + .038 * FMath::Sin(Tau * T));
                });
                Wire(Lead, .085, 24, [&](double T) {
                    return Pane(.5 + Side * .187 * FMath::Sin(UE_DOUBLE_PI * T), .284 + .7 * T);
                });
                Wire(Lead, .076, 16, [&](double T) {
                    return Pane(.5 + Side * (.186 + .314 * T), .616 + .146 * T);
                });
            }
            Wire(Lead, .091, 52, [&](double T) {
                const double R = .057 + .017 * FMath::Cos(3 * Tau * T);
                return Pane(.5 + R * FMath::Sin(Tau * T), .191 + R * .84 * FMath::Cos(Tau * T));
            });

        }
        Turn(Bronze, {{.1,47.25},{3,47.3},{3,47.7},{2.3,47.97},{2,48.47},{1.4,48.68},
                      {.69,49.1},{.53,49.8},{1.02,50.2},{.01,53.78}});
        Wire(Brass, .1, 48, [&](double T) { return Radial(Tau * T) * 2.94 + Up * 47.7; });
    }

    void Lights()
    {
        for (double Side : {-1., 1.})
        {
            const FVector Axis(Side, 0, 0);
            Wire(Bronze, .55, 24, [&](double T) {
                return Axis * (1.6 + 4.6 * T) + Up * (27.5 + 6.65 * (.5 - .5 * FMath::Cos(UE_DOUBLE_PI * T)));
            }, 12);
            const FVector Origin = Up * BulbHeight;
            Turn(Bronze, {{.1,5.25},{1.24,5.6},{1.24,6.2},{1.8,6.56},{1.85,8.85},{.9,9}}, Origin, Axis, 24);
            Turn(Brass, {{1.86,8.2},{1.9,8.55},{1.85,9},{1.28,9.16}}, Origin, Axis, 24);
            Turn(Bulb, {{1.09,8.9},{1.12,9.8},{1.52,10.6},{1.57,12.9},{1.4,13.69},{.89,14.3},
                        {.05,14.55}}, Origin, Axis, 24);
            const FVector Pull = Axis * 8.1;
            for (int32 I = 0; I < 19; ++I)
            {
                const FVector Across = Radial(I % 2 ? 1.12 : -.38);
                Wire(Brass, .064, 10, [&](double T) {
                    return Pull + Across * (.185 * FMath::Cos(Tau * T))
                         + Up * (32.25 - I * .575 + .38 * FMath::Sin(Tau * T));
                }, 5);
            }
            Turn(Bronze, {{.02,16.8},{.6,18},{.86,19.3},{.68,20.4},{.21,21.5},{.23,22}}, Pull, Up, 16);
            for (double Sign : {-1., 1.})
            {
                Wire(Gold, .055, 16, [&](double T) {
                    const double R = FMath::Sin(UE_DOUBLE_PI * T);
                    return Pull + FVector(Sign * .61 * R, .64 * R, 17.2 + 4.35 * T);
                });
            }
        }
    }
};
} // namespace

void BuildJadeLamp(UProceduralMeshComponent& Mesh)
{
    FFixture Lamp, Panes;
    Lamp.Base();
    Lamp.Shade(Panes);
    Lamp.Lights();
    Mesh.CreateMeshSection_LinearColor(0, Lamp.Positions, Lamp.Triangles, Lamp.Normals, Lamp.UV, Lamp.Colors, {}, false);
    Mesh.CreateMeshSection_LinearColor(1, Panes.Positions, Panes.Triangles, Panes.Normals, Panes.UV, Panes.Colors, {}, false);
}
