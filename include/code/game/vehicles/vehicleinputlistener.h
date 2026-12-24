// code/game/vehicles/vehicleinputlistener.h (partial): the actions of who sits in a vehicle, for the vehicle.
#pragma once
#include "code/game/pawn/pawninputlistener.h"

class CActionValue;

class CVehicleInputListener : public ITerminalInputListener {
public:
    virtual void Execute(const CActionValue& actionValue, SContext& context);
};
