#pragma once

#include "Goody.h"
#include "GravityMine.h"
#include "MeshBatch.h"
#include "Mine.h"


// --------------
// The 3D models of what floats around: both kinds of mines, the bonuses, the decoy beacon, and the mini-turret. Drawing only.
class Items
{
public:
    Items();

public:
    // the halos, under everything (the pull field of the gravity mines...)
    void DrawHalo( const Mine & _mine, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const;
    void DrawHalo( const GravityMine & _mine, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const;
    void DrawHalo( const Goody & _goody, const NanoVGRenderer::Frame & _frame, const Vector & _position ) const;

    using Lights = std::vector< LightField::Light >;
    void Draw( const Mine & _mine, const Vector & _position, MeshBatch & _batch, const Lights & _lights ) const;
    void Draw( const GravityMine & _mine, const Vector & _position, MeshBatch & _batch, const Lights & _lights ) const;
    void Draw( const Goody & _goody, const Vector & _position, MeshBatch & _batch, const Lights & _lights ); // its letter comes with DrawLetters
    void DrawDecoy( const Vector & _position, const double _phase, MeshBatch & _batch, const Lights & _lights ) const;
    void DrawTurret( const Vector & _position, const double _heading, MeshBatch & _batch, const Lights & _lights ) const;
    static std::vector< Mesh3D > MineParts( const bool _gravity, const double _radius ); // what a mine breaks into
    void DrawLetters( const NanoVGRenderer::Frame & _frame ); // engraved on the bonuses drawn since the last call

private:
    struct Letter
    {
        const char * text;
        Vector origin, x, y; // the plane it is written on
        double size{ 0 };
    };

    const Mesh3D m_mine, m_gravityMine, m_decoy, m_decoyRing, m_turret;
    std::array< Mesh3D, 4 > m_pods, m_podRings; // one per color scheme
    std::vector< Letter > m_letters;
};
