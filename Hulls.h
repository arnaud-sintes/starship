#pragma once

#include <map>

#include "MeshBatch.h"
#include "Rocket.h"


// --------------
// The 3D hulls of the rockets, generated from what they are made of - nothing is modelled by hand, a better system is a bigger part:
// the tanks follow the propellant capacity, the armor ring the shield, the bell (and the side ones) the main engine, the thruster pods
// the rotators, the guns the laser. The state shows as light: the armor and its seams turn red with the shield, the bands of
// the tanks go out one after the other, and the plates of the armor are torn off one by one. The armor ring (its rail stays) is the hit circle.
// The same parts are what flies away when it is destroyed (see Wreckage). Drawing only.
class Hulls
{
public:
    enum class eKind
    {
        ship,
        chaser,  // forward claws around a pink eye
        wasp,    // a striped dart with a red-hot sting
        sniper,  // a long rail gun between two outriggers
        missile,
    };
    static eKind KindOf( const int _enemyType ); // an Enemy::eType, bosses excluded

    // _guns: beams of a volley (the ship only)
    void Draw( const Rocket & _rocket, const eKind _kind, const int _guns, const Vector & _position, MeshBatch & _batch, const std::vector< LightField::Light > & _lights );
    void DrawAt( const Rocket & _rocket, const eKind _kind, const int _guns, const MeshBatch::Pose & _pose, MeshBatch & _batch, const std::vector< LightField::Light > & _lights );

    struct Nozzle // where a flame comes out
    {
        Vector offset; // from the center of the rocket
        double radius{ 0 };
    };
    static std::vector< Nozzle > MainNozzles( const Rocket & _rocket, const eKind _kind );

    // what can be torn off: the armor plates, always lost in the same order, one after the other
    static int LostPlates( const Rocket & _rocket, const eKind _kind ); // how many are gone with the shield it has left
    static Mesh3D ArmorPlate( const Rocket & _rocket, const eKind _kind, const int _rank ); // the one lost at that rank, in its place
    static std::vector< Mesh3D > Parts( const Rocket & _rocket, const eKind _kind, const int _guns, const int _lostPlates ); // everything it is made of, in place, but the plates already lost

private:
    using Key = std::array< double, 12 >; // everything the shape depends on
    std::map< Key, Mesh3D > m_meshes; // built once per build of a rocket
};
