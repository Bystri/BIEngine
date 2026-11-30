#include "Physics3DEventListener.h"

#include "Physics3D.h"
#include "../EventManager/Events.h"

namespace BIEngine {

const EventType EvtData_Phys3DTrigger_Enter::sk_EventType(0x99358c15);
const EventType EvtData_Phys3DTrigger_Leave::sk_EventType(0x3f49c41f);
const EventType EvtData_Phys3DCollision::sk_EventType(0x54c58d0d);
const EventType EvtData_Phys3DSeparation::sk_EventType(0x3dcea6e1);

} // namespace BIEngine
