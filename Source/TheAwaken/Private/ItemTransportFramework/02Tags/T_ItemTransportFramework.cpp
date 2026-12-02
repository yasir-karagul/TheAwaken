#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_PacketSent, "Transport.PacketSent", "A packet left an end or a partway point (B09 §7). Server; clients raise it locally from the line actor.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_PacketArrived, "Transport.PacketArrived", "A packet left the line: arrived, landed loose or dropped at a break (B09 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_RideStarted, "Transport.RideStarted", "A player started riding a line (B09 3.11, A101).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_RideEnded, "Transport.RideEnded", "A ride ended; the payload carries the reason (B09 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_Idle, "Transport.State.Idle", "Nothing is on the line (B09 §5).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_InTransit, "Transport.State.InTransit", "A packet or a rider is on the line. Also the use tag on the two end pieces (Doc B01 BD12).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_Riding, "Transport.State.Riding", "On a player while they ride a line (B09 §5, PROPOSED). Replicated loose tag.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_DestinationFull, "Transport.FailReason.DestinationFull", "The far end's storage cannot take it (B09 3.8, A104).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_CapReached, "Transport.FailReason.CapReached", "Too many packets in transit on this line or in the world (B09 3.10, A104).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_WrongWay, "Transport.FailReason.WrongWay", "Sent from the lower end of a one-way line (B09 3.6, A104).");
