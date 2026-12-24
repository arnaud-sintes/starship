#pragma once

#include "Backdrop.h"
#include "MeshBatch.h"
#include "SpriteBatch.h"


// --------------
// The place where it all happens, between the gas and the lens: asteroids and wrecks drifting far behind, at different depths, the
// blockade of the guild on the horizon of stage 1, the planet Stellis Secura growing from one mission to the next, and now and then a rock
// passing right in front of the camera. It never ends and never repeats: everything comes from the hash of its cell.
// Scenery only: nothing here can be touched, all of it is darker than what can.
class Scenery
{
public:
    Scenery();

public:
    struct View
    {
        Vector screen;         // logical dimension
        Vector travel;         // world position of the middle of the screen
        double closeness{ 1 }; // size of what is far compared to the world, see Backdrop
        Vector sky;            // dimension of the whole sky on that screen: larger than it when the camera closes in
        double presence{ 1 };  // [ 0, 1 ] less while a jump leaves the place
        double seconds{ 0 };
        int progress{ 0 };     // of the missions, see StageDirector
        Color_d haze;          // the color of the distance
    };
    static Backdrop::Landmark Planet( const View & _view );
    void DrawFar( const View & _view, const LightField & _lights, MeshBatch & _meshes, SpriteBatch & _sprites ) const; // into the current target
    void AddNear( const View & _view, SpriteBatch & _sprites ) const;

private:
    void _AddDrifters( const View & _view, const LightField & _lights, MeshBatch & _meshes ) const;
    void _AddFleet( const View & _view, MeshBatch & _meshes, SpriteBatch & _sprites ) const;

private:
    std::vector< Mesh3D > m_rocks, m_wrecks; // of radius 1
    const Mesh3D m_barge;                    // of length 2
};
