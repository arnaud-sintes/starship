#pragma once

#include "Hulls.h"
#include "World.h"


// --------------
// What is left of what was destroyed: the very parts it was built from (armor plates, tanks, wings, horns, chunks of planet...), thrown away
// red-hot, tumbling, cooling down, lit by the next blast, then gone. They are darker than anything dangerous, and touch nothing:
// drawing only. Lives at the pace of the simulation, owned by the Effects.
class Wreckage
{
public:
    struct Piece
    {
        Mesh3D mesh; // around its own center
        Vector position, momentum;
        Vector3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 }; // where its axes point
        Vector3 axis{ 0, 0, 1 }; // it tumbles around it
        double spin{ 0 };
        double extent{ 0 };
        double age{ 0 }, life{ 1 };
        double heat{ 1 }; // when it was torn off
        double skin{ 0.5 }; // how much of it is seen on its surface: metal glows, rock doesn't
        Color_d fire{ 1, 0.5, 0.18 };

        double Heat() const { return heat * std::exp( -age / ( 20 + 0.5 * extent ) ); } // still red-hot, the large ones for longer
    };

    void Break( const World::Loss & _loss, const int _lostPlates, const int _guns ); // _lostPlates: already gone, _guns: of the ship
    void Shed( const Rocket & _rocket, const Hulls::eKind _kind, const int _rank ); // an armor plate torn off by a hit, see Hulls::ArmorPlate
    void Update( const World & _world );
    void Clear() { m_pieces.clear(); }
    const std::vector< Piece > & Pieces() const { return m_pieces; }

    static MeshBatch::Pose PoseOf( const Piece & _piece, const Vector & _origin );
    static MeshBatch::Tint TintOf( const Piece & _piece );
    static std::array< MeshBatch::Paint, 1 > PaintsOf( const Piece & _piece ); // 1: the broken sides, burning longer than the surface

private:
    // a part of something standing at _origin, given in its model space
    void _Throw( Mesh3D && _part, const MeshBatch::Pose & _pose, const Vector & _momentum, const double _strength, const double _life, const double _heat, const Color_d & _fire, const double _skin = 0.5, const double _scale = 1 );

private:
    static constexpr size_t m_maxPieces{ 320 };
    std::vector< Piece > m_pieces;
};
