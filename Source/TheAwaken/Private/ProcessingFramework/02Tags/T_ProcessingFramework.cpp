#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_HeatSource, "Station.HeatSource", "A lit fire a job can cook or boil on (B10 3.3).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_DryingRack, "Station.DryingRack", "Dries meat and fish by time (B10 3.1).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_SoilPlot, "Station.SoilPlot", "Grows a planted seed into a crop (B10 3.2).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_Sawmill, "Station.Sawmill", "Cuts logs in repeat mode (B10, Doc B01 3.10). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_Furnace, "Station.Furnace", "Smelts in repeat mode (B10 3.4). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_InProgress, "Processing.State.InProgress", "A job is running (B10 §5). Also the use tag on the station piece (Doc B01 BD12).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_Ready, "Processing.State.Ready", "Output waits to be collected (B10 §5). Also the holding tag on the station piece.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_Paused, "Processing.State.Paused", "The job waits for heat, room or the growing season, with its progress kept (B10 §5).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobStarted, "Processing.JobStarted", "A job started (B10 §7). Local on every machine.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobReady, "Processing.JobReady", "Output is waiting (B10 §7). Local on every machine.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobInterrupted, "Processing.JobInterrupted", "A job paused or was lost; the payload carries the reason (B10 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_HeatLost, "Processing.Reason.HeatLost", "The fire went out or its fuel ended (B10 3.3). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_OutputFull, "Processing.Reason.OutputFull", "Repeat mode: the station's output space is full (B10 3.4). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_Season, "Processing.Reason.Season", "A crop waits through Winter or Snowy (B10 3.5). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_StationLost, "Processing.Reason.StationLost", "The station collapsed or was destroyed; its items dropped (B10 A92). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_NoRecipe, "Processing.FailReason.NoRecipe", "This station cannot process that item. PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_RequirementNotMet, "Processing.FailReason.RequirementNotMet", "The station's requirement is not met now (an unlit fire). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_NothingToCollect, "Processing.FailReason.NothingToCollect", "Nothing is ready (or another player collected it first). PROPOSED.");
