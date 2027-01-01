// Karte aller Amp- und Boxstimmen fuer den Sound-Finder, gemessen mit GlutkernTests finderkarte: Zerre (bei Boxen Bass), Hoehen, Mitten.
// Jede Spalte ist auf Mitte 0 und Streuung 1 gebracht, dort liegen aehnliche Klaenge nah beieinander. Kommen Stimmen dazu, neu messen.
#pragma once
namespace suche
{
inline const float ampSpot[][3] {
    { -1.23f, -1.59f, 0.97f },   // Klar
    { -1.02f, -1.55f, 1.31f },   // Glanz
    { -0.15f, -1.17f, 1.70f },   // Britisch
    { -0.46f, -1.59f, 1.88f },   // Boutique
    { 1.22f, 0.46f, -0.96f },   // Modern
    { -1.18f, -1.98f, 2.01f },   // Bass
    { -1.25f, -1.60f, 0.90f },   // Akustik
    { -1.28f, -1.74f, 1.66f },   // ARE Acoustic
    { -1.26f, -1.68f, 1.67f },   // Flat Acoustic
    { -1.22f, -1.13f, 1.26f },   // Tone Star Lead
    { -1.27f, -0.92f, -0.20f },   // Acoustic Sim
    { 0.34f, -0.03f, -0.52f },   // PG Crunch
    { 0.86f, 1.14f, 0.05f },   // British 800
    { 1.33f, 1.12f, -0.56f },   // Archon Lead
    { -1.54f, -0.37f, -0.90f },   // GK-800
    { 0.43f, 0.71f, -0.60f },   // British Lead
    { -1.27f, -0.67f, -0.04f },   // Mk Mini II
    { -1.37f, -1.88f, 2.50f },   // SV Blue
    { 1.31f, 1.58f, -1.57f },   // Harmonic Halo
    { -1.51f, -1.22f, 2.50f },   // Lo-Fi Box
    { -1.11f, -0.72f, -0.23f },   // Jazz Clean
    { -0.70f, -0.43f, -0.15f },   // Match 30
    { -0.82f, -0.64f, 0.27f },   // AC Chime
    { -0.56f, -0.44f, 0.25f },   // Dumbel 50
    { -0.39f, -0.49f, -0.19f },   // Bassmaster
    { 0.45f, 0.77f, -1.33f },   // BE 101
    { -1.26f, -0.57f, 0.77f },   // PG Clean
    { -0.66f, -0.29f, -0.99f },   // TwoStone Studio
    { -1.37f, -1.98f, 0.98f },   // Tone Mallet
    { 1.35f, 1.15f, -0.58f },   // Insanity III
    { 1.34f, 0.88f, 0.08f },   // Treadplate
    { -1.23f, -0.51f, -0.23f },   // Blackface 63
    { 1.34f, 1.23f, -0.60f },   // SLO
    { -0.25f, 0.03f, 0.24f },   // Route 66
    { -0.05f, 0.22f, 0.36f },   // Tangerine 30
    { 1.31f, 0.94f, -0.09f },   // California Mk IV
    { 1.29f, 1.20f, -1.26f },   // Tangerine Rock
    { 1.24f, 1.42f, -0.98f },   // Briton
    { -0.33f, 0.25f, 1.69f },   // Ecstasy 100
    { 1.26f, 1.33f, -0.41f },   // VH-4
    { 0.48f, 0.80f, -0.02f },   // Ecstasy Rot
    { 1.18f, 1.00f, -1.37f },   // Ecstasy Blau
    { -1.17f, -1.07f, -1.17f },   // Tone Star Boost
    { -0.76f, -0.57f, -0.68f },   // Jazz Dist
    { -0.48f, -0.21f, -0.01f },   // Dumbel Lead
};
inline const float boxSpot[][3] {
    { -0.62f, 1.22f, -0.62f },   // 1x12 offen
    { -0.63f, 2.08f, -1.23f },   // 2x12 hell
    { 0.15f, 0.28f, -0.11f },   // 4x12 warm
    { 0.29f, 1.85f, -1.62f },   // 4x12 modern
    { -0.11f, -0.36f, 0.51f },   // 8x10 Bass
    { -0.26f, 1.67f, -1.22f },   // Akustik
    { 1.34f, -0.65f, -0.09f },   // VH-4
    { 0.28f, 1.05f, -0.90f },   // Insanity
    { 0.57f, 0.44f, -0.92f },   // Ecstasy
    { -0.87f, -0.91f, 1.46f },   // Bassmaster
    { 0.88f, 1.12f, -1.67f },   // Archon
    { -0.19f, -0.18f, 0.40f },   // Blackface
    { 0.48f, -0.19f, -0.29f },   // Halo
    { -1.60f, -0.29f, 1.22f },   // PG Clean
    { 0.03f, 0.81f, -0.49f },   // SLO
    { -0.01f, -1.15f, 0.86f },   // BE 101
    { 0.12f, 0.95f, -0.93f },   // Treadplate
    { -0.47f, 0.22f, 0.33f },   // British Lead
    { 0.28f, 0.15f, -0.29f },   // Jazz
    { 0.80f, -0.57f, -0.07f },   // Tangerine
    { -1.11f, -0.26f, 0.90f },   // AC Chime
    { -1.35f, -0.72f, 1.50f },   // Match
    { -1.16f, -1.04f, 1.52f },   // Lo-Fi
    { 1.17f, -0.63f, -0.22f },   // British 800
    { -0.92f, -0.14f, 0.96f },   // Dumbel
    { -0.56f, -1.24f, 1.52f },   // Tone Star
    { 1.51f, -2.50f, 2.50f },   // SV Blue
    { 2.50f, -2.19f, -1.21f },   // Tone Mallet
    { -1.66f, 1.58f, -0.17f },   // Acoustic Sim
    { -1.14f, 0.62f, 0.41f },   // Flat
    { -1.14f, -0.08f, 0.57f },   // ARE
    { -0.28f, -0.04f, 0.11f },   // Neutral
};
} // namespace suche
