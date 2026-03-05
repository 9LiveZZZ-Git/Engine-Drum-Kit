#include "SynthEngine.h"
#include "Engines/PistonEngine.h"
#include "Engines/RotaryEngine.h"
#include "Engines/TurbineEngine.h"
#include "Engines/StirlingEngine.h"

std::unique_ptr<SynthEngine> createEngine (EngineType type)
{
    switch (type)
    {
        case EngineType::piston:   return std::make_unique<PistonEngine>();
        case EngineType::rotary:   return std::make_unique<RotaryEngine>();
        case EngineType::turbine:  return std::make_unique<TurbineEngine>();
        case EngineType::stirling: return std::make_unique<StirlingEngine>();
        default:                   return std::make_unique<PistonEngine>();
    }
}
