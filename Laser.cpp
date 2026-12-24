#include "Laser.h"


void Laser::Refresh()
{
    dynamic.positionA = position;
    dynamic.positionB = dynamic.positionA + momentum;
}


void Laser::Update()
{
    position += momentum;
    Refresh();
}
