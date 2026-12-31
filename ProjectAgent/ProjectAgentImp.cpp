///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

// ProjectAgentImp.cpp : Implementation of CProjectAgentImp
#include "stdafx.h"
#include <System\DateTime.h>
#include <System\Logger.h>
#include "ProjectAgent.h"
#include "ProjectAgentImp.h"
#include "StrengthCurveFitter.h"
#include "InputRuleSet.h"
#include "LibraryEntryUse.h"
#include <PsgLib/PGSExceptions.h>
#include <EAF/EAFNotification.h>
#include <EAF/EAFTransactions.h>
#include <algorithm>
#include <typeinfo>
#include <map>
#include <MathEx.h>
#include <Units\Convert.h>
#include <StrData.cpp>

#include <GeomModel\GeomModel.h>

#include <psglib\psglib.h>
#include <WBFLTools\StructuredStorageComAdapter.h>
#include <WBFLTools\StructuredStorageShim.h>
#include <psgLib\BeamFamilyManager.h>

#include <LRFD\StrandPool.h>

#include <IFace\PrestressForce.h>
#include <IFace\ExtendUI.h>
#include <EAF/EAFStatusCenter.h>
#include <IFace\UpdateTemplates.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Intervals.h>
#include <IFace\Bridge.h>
#include <IFace\Transactions.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\DocumentType.h>
#include <IFace\BeamFactory.h>

#include <EAF\EAFDocument.h>

// transactions executed by this agent
#include "txnEditBridgeDescription.h"

#include <EAF/AutoProgress.h>
#include <PgsExt\InputStatus.h>
#include <PsgLib\GirderLabel.h>
#include <PsgLib\Helpers.h>
#include <PsgLib\GirderData.h>

#include <PsgLib/SlabOffsetCriteria.h>
#include <PsgLib/HaulingCriteria.h>
#include <PsgLib/SpecLibraryEntry.h>
#include <psgLib/DuctLibraryEntry.h>

#include "HaunchDepthInputConversionTool.h"

#include <checks.h>
#include <comdef.h>

#include "XSectionData.h"


#include <psgLib/OldHaulTruck.h>
#include <psgLib/RefactoredSpecLibraryParameters.h>
#include <psgLib/SpecificationCriteria.h>
#include <psgLib/CreepCriteria.h>
#include <psgLib/LimitsCriteria.h>
#include <psgLib/LiftingCriteria.h>
#include <psgLib/StrandSlopeCriteria.h>
#include <psgLib/HarpedStrandDesignCriteria.h>
#include <psgLib/HaunchCriteria.h>
#include <psgLib/DeadLoadDistributionCriteria.h>
#include <psgLib/BearingCriteria.h>
#include <psgLib/PrincipalTensionStressCriteria.h>
#include <psgLib/MomentCapacityCriteria.h>
#include <System\Flags.h>
#include <GenericBridgeModel/GirderSection.h>

namespace
{
   // The spacing of the girders in a file, changed to one that the girders can have. A file saved by the program always has one.
   PGS::Beams::BeamSpacing RequireSpacing(const std::optional<PGS::Beams::BeamSpacing>& spacing)
   {
      if (!spacing) PGS_THROW_INPUT(InvalidValue, _T("The girder spacing can't be changed to one that this type of girder can have."));
      return *spacing;
   }
}


// set a tolerance for IsEqual's in this class. Main reason for having the 
// IsEqual's is to prevent errant data changes from conversion round-off in dialogs.
static const Float64 DLG_TOLER = 1.0e-06;
static const Float64 STN_TOLER = 1.0e-07;

// declare some needed functions
static bool IsValidStraightStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry);
static bool IsValidHarpedStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry);
static bool IsValidTemporaryStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry);

#define COMPUTE_LLDF -1


/////////////////////////////////////////////////////////////////////////////
// CProjectAgentImp
CProjectAgentImp::CProjectAgentImp()
{
   m_pBroker = 0;
   m_pLibMgr = 0;

   m_Properties.BridgeName = _T("");
   m_Properties.BridgeID   = _T("");
   m_Properties.JobNumber  = _T("");
   m_Properties.Engineer   = _T("");
   m_Properties.Company    = _T("");
   m_Properties.Comments   = _T("");

   m_Specification.AnalysisType = pgsTypes::Envelope;
   m_bGetAnalysisTypeFromLibrary = false;

   // Initialize Environment Data
   m_Environment.ExposureCondition = pgsTypes::ExposureCondition::Normal;
   m_Environment.ClimateCondition = pgsTypes::ClimateCondition::Cold;
   m_Environment.RelHumidity = 75.;

   // Initialize Alignment Data
   m_AlignmentOffset_Temp = 0;
   m_bUseTempAlignmentOffset = true;

   m_AlignmentData2.Direction = 0;
   m_AlignmentData2.xRefPoint = 0;
   m_AlignmentData2.yRefPoint = 0;
   m_AlignmentData2.RefStation = 0;

   m_ProfileData2.Station = 0;
   m_ProfileData2.Elevation = 0;
   m_ProfileData2.Grade = 0;

   RoadwaySectionTemplate cd;
   cd.Station = 0.0;
   cd.LeftSlope = -0.02;
   cd.RightSlope = -0.02;
   m_RoadwaySectionData.slopeMeasure = RoadwaySectionData::RelativeToAlignmentPoint;
   m_RoadwaySectionData.NumberOfSegmentsPerSection = 2;
   m_RoadwaySectionData.AlignmentPointIdx = 1;
   m_RoadwaySectionData.ProfileGradePointIdx = 1;
   m_RoadwaySectionData.RoadwaySectionTemplates.push_back(cd);

   m_LoadModifiers.DuctilityLevel   = ILoadModifiers::Level::Normal;
   m_LoadModifiers.ImportanceLevel  = ILoadModifiers::Level::Normal;
   m_LoadModifiers.RedundancyLevel  = ILoadModifiers::Level::Normal;
   m_LoadModifiers.DuctilityFactor  = 1.0;
   m_LoadModifiers.ImportanceFactor = 1.0;
   m_LoadModifiers.RedundancyFactor = 1.0;

   m_Specification.pEntry = 0;
   m_Rating.pEntry = 0;

   m_LibObserver.SetAgent( this );

   m_PendingEvents = 0;
   m_EventHoldCount = 0;
   m_bFiringEvents = false;

   // Default live loads is HL-93 for design, nothing for permit
   LiveLoadSelection selection;
   selection.EntryName = _T("HL-93");
   m_LiveLoads.SelectedLiveLoads[pgsTypes::lltDesign].insert(selection);

   selection.EntryName = _T("Fatigue");
   m_LiveLoads.SelectedLiveLoads[pgsTypes::lltFatigue].insert(selection);

   selection.EntryName = _T("AASHTO Legal Loads");
   m_LiveLoads.SelectedLiveLoads[pgsTypes::lltLegalRating_Routine].insert(selection);

   selection.EntryName = _T("Notional Rating Load (NRL)");
   m_LiveLoads.SelectedLiveLoads[pgsTypes::lltLegalRating_Special].insert(selection);

   selection.EntryName = _T("Emergency Vehicles");
   m_LiveLoads.SelectedLiveLoads[pgsTypes::lltLegalRating_Emergency].insert(selection);

   // Default impact factors
   m_LiveLoads.TruckImpact[pgsTypes::lltDesign]  = 0.33;
   m_LiveLoads.TruckImpact[pgsTypes::lltPermit]  = 0.00;
   m_LiveLoads.TruckImpact[pgsTypes::lltFatigue] = 0.15;
   m_LiveLoads.TruckImpact[pgsTypes::lltPedestrian] = -1000.0; // obvious bogus value
   m_LiveLoads.TruckImpact[pgsTypes::lltLegalRating_Routine]  = 0.10; // assume new, smooth riding surface
   m_LiveLoads.TruckImpact[pgsTypes::lltLegalRating_Special] = 0.10;
   m_LiveLoads.TruckImpact[pgsTypes::lltLegalRating_Emergency] = 0.10;
   m_LiveLoads.TruckImpact[pgsTypes::lltPermitRating_Routine] = 0.10;
   m_LiveLoads.TruckImpact[pgsTypes::lltPermitRating_Special] = 0.10;

   m_LiveLoads.LaneImpact[pgsTypes::lltDesign]  = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltPermit]  = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltFatigue] = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltPedestrian] = -1000.0; // obvious bogus value
   m_LiveLoads.LaneImpact[pgsTypes::lltLegalRating_Routine]  = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltLegalRating_Special] = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltLegalRating_Emergency] = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltPermitRating_Routine]  = 0.00;
   m_LiveLoads.LaneImpact[pgsTypes::lltPermitRating_Special]  = 0.00;

   // Default for versions of PGSuper before this was an option was to sum pedestrian with vehicular
   m_LiveLoads.PedestrianLoadApplicationType[pgsTypes::lltDesign] = ILiveLoads::PedConcurrentWithVehicular;
   m_LiveLoads.PedestrianLoadApplicationType[pgsTypes::lltPermit] = ILiveLoads::PedConcurrentWithVehicular;
   m_LiveLoads.PedestrianLoadApplicationType[pgsTypes::lltFatigue] = ILiveLoads::PedDontApply;

   m_Rating.bExcludeLegalLoadLaneLoading = false;
   m_Rating.bIncludePedestrianLiveLoad = false;
   m_Rating.SpecialPermitType = pgsTypes::ptSingleTripWithEscort;

   m_Specification.RangeOfApplicabilityAction = WBFL::LRFD::RangeOfApplicabilityAction::Enforce;
   m_bGetIgnoreROAFromLibrary = true;

   m_bUpdateJackingForce = true;

   // rating parameters
   m_Rating.ADTT = -1; // unknown
   m_Rating.SystemFactorFlexure = 1.0;
   m_Rating.SystemFactorShear   = 1.0;

   m_Rating.AllowableYieldStressCoefficient = 0.9;

   m_Rating.gDC.fill(0);
   m_Rating.gDW.fill(0);
   m_Rating.gCR.fill(0);
   m_Rating.gRE.fill(0);
   m_Rating.gSH.fill(0);
   m_Rating.gPS.fill(0);
   m_Rating.gLL.fill(0);

   m_Rating.gDC[pgsTypes::StrengthI_Inventory] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthI_Inventory] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthI_Inventory] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthI_Inventory] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthI_Inventory] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthI_Inventory] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthI_Inventory] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::StrengthI_Operating] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthI_Operating] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthI_Operating] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthI_Operating] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthI_Operating] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthI_Operating] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthI_Operating] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_Inventory] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_Inventory] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_Operating] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_Operating] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::StrengthI_LegalRoutine] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthI_LegalRoutine] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthI_LegalRoutine] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthI_LegalRoutine] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthI_LegalRoutine] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthI_LegalRoutine] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthI_LegalRoutine] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_LegalRoutine] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_LegalRoutine] = 1.00;

   m_Rating.gDC[pgsTypes::StrengthI_LegalSpecial] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthI_LegalSpecial] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthI_LegalSpecial] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthI_LegalSpecial] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthI_LegalSpecial] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthI_LegalSpecial] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthI_LegalSpecial] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_LegalSpecial] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_LegalSpecial] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::StrengthI_LegalEmergency] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthI_LegalEmergency] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthI_LegalEmergency] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthI_LegalEmergency] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthI_LegalEmergency] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthI_LegalEmergency] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthI_LegalEmergency] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_LegalEmergency] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_LegalEmergency] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::StrengthII_PermitRoutine] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthII_PermitRoutine] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthII_PermitRoutine] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthII_PermitRoutine] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthII_PermitRoutine] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthII_PermitRoutine] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceI_PermitRoutine] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_PermitRoutine] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_PermitRoutine] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::StrengthII_PermitSpecial] = 1.25;
   m_Rating.gDW[pgsTypes::StrengthII_PermitSpecial] = 1.50;
   m_Rating.gCR[pgsTypes::StrengthII_PermitSpecial] = 1.00;
   m_Rating.gSH[pgsTypes::StrengthII_PermitSpecial] = 1.00;
   m_Rating.gRE[pgsTypes::StrengthII_PermitSpecial] = 1.00;
   m_Rating.gPS[pgsTypes::StrengthII_PermitSpecial] = 1.00;
   m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceI_PermitSpecial] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial] = COMPUTE_LLDF;

   m_Rating.gDC[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gDW[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gCR[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gSH[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gRE[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gPS[pgsTypes::ServiceIII_PermitSpecial] = 1.00;
   m_Rating.gLL[pgsTypes::ServiceIII_PermitSpecial] = COMPUTE_LLDF;

   m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory] = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating] = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine]    = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special]    = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency]  = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine]   = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));
   m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special]   = TensionStressParams(WBFL::Units::ConvertToSysUnits(0.19, WBFL::Units::Measure::SqrtKSI), false, WBFL::Units::ConvertToSysUnits(0.6, WBFL::Units::Measure::KSI));

   m_Rating.bCheckYieldStress[pgsTypes::lrDesign_Inventory] = false;
   m_Rating.bCheckYieldStress[pgsTypes::lrDesign_Operating] = false;
   m_Rating.bCheckYieldStress[pgsTypes::lrLegal_Routine]    = false;
   m_Rating.bCheckYieldStress[pgsTypes::lrLegal_Special] = false;
   m_Rating.bCheckYieldStress[pgsTypes::lrLegal_Emergency] = false;
   m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Routine]   = true;
   m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Special]   = true;

   m_Rating.bRateForStress[pgsTypes::lrDesign_Inventory] = true;
   m_Rating.bRateForStress[pgsTypes::lrDesign_Operating] = false; // see MBE C6A.5.4.1
   m_Rating.bRateForStress[pgsTypes::lrLegal_Routine]    = true;
   m_Rating.bRateForStress[pgsTypes::lrLegal_Special] = true;
   m_Rating.bRateForStress[pgsTypes::lrLegal_Emergency] = true;
   m_Rating.bRateForStress[pgsTypes::lrPermit_Routine]   = false;
   m_Rating.bRateForStress[pgsTypes::lrPermit_Special]   = false;

   m_Rating.bRateForShear[pgsTypes::lrDesign_Inventory] = true;
   m_Rating.bRateForShear[pgsTypes::lrDesign_Operating] = true;
   m_Rating.bRateForShear[pgsTypes::lrLegal_Routine]    = true;
   m_Rating.bRateForShear[pgsTypes::lrLegal_Special] = true;
   m_Rating.bRateForShear[pgsTypes::lrLegal_Emergency] = true;
   m_Rating.bRateForShear[pgsTypes::lrPermit_Routine]   = true;
   m_Rating.bRateForShear[pgsTypes::lrPermit_Special]   = true;

   m_Rating.bEnableRating[pgsTypes::lrDesign_Inventory] = true;
   m_Rating.bEnableRating[pgsTypes::lrDesign_Operating] = true;
   m_Rating.bEnableRating[pgsTypes::lrLegal_Routine]    = true;
   m_Rating.bEnableRating[pgsTypes::lrLegal_Special] = true;
   m_Rating.bEnableRating[pgsTypes::lrLegal_Emergency] = true;
   m_Rating.bEnableRating[pgsTypes::lrPermit_Routine]   = false;
   m_Rating.bEnableRating[pgsTypes::lrPermit_Special]   = false;

   m_LiveLoads.ReservedLiveLoads.reserve(6);
   m_LiveLoads.ReservedLiveLoads.push_back(_T("HL-93"));
   m_LiveLoads.ReservedLiveLoads.push_back(_T("Fatigue"));
   m_LiveLoads.ReservedLiveLoads.push_back(_T("AASHTO Legal Loads"));
   m_LiveLoads.ReservedLiveLoads.push_back(_T("Notional Rating Load (NRL)"));
   m_LiveLoads.ReservedLiveLoads.push_back(_T("Single-Unit SHVs"));
   m_LiveLoads.ReservedLiveLoads.push_back(_T("Emergency Vehicles"));

   m_ConstructionLoad = 0;

   m_Specification.bIgnoreEffectiveFlangeWidthLimits = false;

   m_Losses.bIgnoreCreepEffects = false;
   m_Losses.bIgnoreShrinkageEffects = false;
   m_Losses.bIgnoreRelaxationEffects = false;

   m_Losses.bGeneralLumpSum               = false;
   m_Losses.BeforeXferLosses              = 0;
   m_Losses.AfterXferLosses               = 0;
   m_Losses.LiftingLosses                 = 0;
   m_Losses.ShippingLosses                = WBFL::Units::ConvertToSysUnits(20,WBFL::Units::Measure::KSI);
   m_Losses.BeforeTempStrandRemovalLosses = m_Losses.ShippingLosses;
   m_Losses.AfterTempStrandRemovalLosses  = m_Losses.ShippingLosses;
   m_Losses.AfterDeckPlacementLosses      = m_Losses.ShippingLosses;
   m_Losses.AfterSIDLLosses               = m_Losses.ShippingLosses;
   m_Losses.FinalLosses                   = m_Losses.ShippingLosses;

   m_Losses.Dset_PT                = WBFL::Units::ConvertToSysUnits(0.375,WBFL::Units::Measure::Inch);
   m_Losses.WobbleFriction_PT      = WBFL::Units::ConvertToSysUnits(0.0002,WBFL::Units::Measure::PerFeet);
   m_Losses.FrictionCoefficient_PT = 0.25;

   m_Losses.Dset_TTS                = WBFL::Units::ConvertToSysUnits(0.375,WBFL::Units::Measure::Inch);
   m_Losses.WobbleFriction_TTS      = WBFL::Units::ConvertToSysUnits(0.0002,WBFL::Units::Measure::PerFeet);
   m_Losses.FrictionCoefficient_TTS = 0.25;


   m_BridgeStabilityStatusItemID = INVALID_ID;

   m_LoadManager.SetTimelineManager(m_BridgeDescription.GetTimelineManager());

   m_bUpdateUserDefinedLoads = false;
}

CProjectAgentImp::~CProjectAgentImp()
{
}

HRESULT CProjectAgentImp::SpecificationProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   USES_CONVERSION;

   HRESULT hr = S_OK;
   if ( pSave )
   {
      pSave->BeginUnit(_T("Specification"),2.0);
      hr = pSave->put_Property(_T("Spec"),CComVariant(pObj->m_Specification.Name.c_str()));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("AnalysisType"),CComVariant(pObj->m_Specification.AnalysisType));
      if ( FAILED(hr) )
      {
         return hr;
      }

      pSave->EndUnit();
   }
   else
   {
      pLoad->BeginUnit(_T("Specification"));

      Float64 version;

      pLoad->get_Version(&version);

      CComVariant var;
      var.vt = VT_BSTR;
      hr = pLoad->get_Property(_T("Spec"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }

      pObj->m_Specification.Name = OLE2T(var.bstrVal);

      if ( 1 < version )
      {
         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("AnalysisType"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Specification.AnalysisType = (pgsTypes::AnalysisType)var.lVal;
         pObj->m_bGetAnalysisTypeFromLibrary = false;
      }
      else
      {
         pObj->m_bGetAnalysisTypeFromLibrary = true;
      }

      pLoad->EndUnit();
   }

   return S_OK;
}

HRESULT CProjectAgentImp::EffectiveFlangeWidthProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      hr = pSave->BeginUnit(_T("EffectiveFlangeWidth"),1.0);
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("IgnoreLimits"),CComVariant(pObj->m_Specification.bIgnoreEffectiveFlangeWidthLimits ? VARIANT_TRUE : VARIANT_FALSE));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->EndUnit();
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      Float64 parent_version;
      pLoad->get_Version(&parent_version);
      if ( 3.0 <= parent_version )
      {
         hr = pLoad->BeginUnit(_T("EffectiveFlangeWidth"));
         if ( FAILED(hr) )
         {
            return hr;
         }

         CComVariant var;
         var.vt = VT_BOOL;
         hr = pLoad->get_Property(_T("IgnoreLimits"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Specification.bIgnoreEffectiveFlangeWidthLimits = (var.boolVal == VARIANT_TRUE ? true : false);

         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }

      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::EnvironmentProc(IStructuredSave* pSave, IStructuredLoad* pLoad, std::shared_ptr<IEAFProgress> pProgress, CProjectAgentImp* pObj)
{
    HRESULT hr = S_OK;
    if (pSave)
    {
        hr = pSave->put_Property(_T("ExpCond"), CComVariant((int)pObj->m_Environment.ExposureCondition));
        if (FAILED(hr))
            return hr;

        hr = pSave->put_Property(_T("RelHumidity"), CComVariant(pObj->m_Environment.RelHumidity));
        if (FAILED(hr))
            return hr;

        // added in version 2 of the data block
        hr = pSave->put_Property(_T("ClimCond"), CComVariant((int)pObj->m_Environment.ClimateCondition));
        if (FAILED(hr))
            return hr;

    }
    else
    {
        Float64 version;
        pLoad->get_Version(&version);

        CComVariant var;
        var.vt = VT_I4;
        hr = pLoad->get_Property(_T("ExpCond"), &var);
        if (FAILED(hr))
        {
            return hr;
        }
        pObj->m_Environment.ExposureCondition = (pgsTypes::ExposureCondition)var.iVal;

        var.vt = VT_R8;
        hr = pLoad->get_Property(_T("RelHumidity"), &var);
        if (FAILED(hr))
        {
            return hr;
        }
        pObj->m_Environment.RelHumidity = var.dblVal;

        if (1.0 < version)
        {
            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("ClimCond"), &var);
            if (FAILED(hr))
            {
                return hr;
            }
            pObj->m_Environment.ClimateCondition = (pgsTypes::ClimateCondition)var.dblVal;
        }

    }

    return S_OK;
}


HRESULT CProjectAgentImp::RatingSpecificationProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   USES_CONVERSION;

   HRESULT hr = S_OK;
   if ( pSave )
   {
      pSave->BeginUnit(_T("RatingSpecification"),2.0);
      hr = pSave->put_Property(_T("Name"),CComVariant(pObj->m_Rating.Name.c_str()));
      if ( FAILED(hr) )
      {
         return hr;
      }

      pSave->put_Property(_T("SystemFactorFlexure"), CComVariant(pObj->m_Rating.SystemFactorFlexure));
      pSave->put_Property(_T("SystemFactorShear"),   CComVariant(pObj->m_Rating.SystemFactorShear));
      pSave->put_Property(_T("ADTT"),CComVariant(pObj->m_Rating.ADTT));
      pSave->put_Property(_T("IncludePedestrianLiveLoad"),CComVariant(pObj->m_Rating.bIncludePedestrianLiveLoad));

      pSave->BeginUnit(_T("DesignInventoryRating"),5.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrDesign_Inventory]));
      pSave->put_Property(_T("DC_StrengthI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("DW_StrengthI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("CR_StrengthI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("SH_StrengthI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("RE_StrengthI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("PS_StrengthI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("LL_StrengthI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthI_Inventory]));
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_Inventory]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].bLimitStress)); // added in version 5
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].fMax)); // added in version 5
      }
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrDesign_Inventory]));
      pSave->EndUnit(); // DesignInventoryRating

      pSave->BeginUnit(_T("DesignOperatingRating"),5.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrDesign_Operating]));
      pSave->put_Property(_T("DC_StrengthI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("DW_StrengthI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("CR_StrengthI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("SH_StrengthI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("RE_StrengthI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("PS_StrengthI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("LL_StrengthI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthI_Operating]));
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_Operating]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].bLimitStress)); // added in version 5
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].fMax)); // added in version 5
      }
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrDesign_Operating]));
      pSave->EndUnit(); // DesignOperatingRating

      pSave->BeginUnit(_T("LegalRoutineRating"),5.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Routine]));
      pSave->put_Property(_T("DC_StrengthI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("DW_StrengthI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("CR_StrengthI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("SH_StrengthI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("RE_StrengthI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("PS_StrengthI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("LL_StrengthI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalRoutine]));
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalRoutine]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].bLimitStress)); // added in version 5
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].fMax)); // added in version 5
      }
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Routine]));
      pSave->put_Property(_T("RateForStress"),CComVariant(pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Routine]));
      pSave->put_Property(_T("ExcludeLegalLoadLaneLoading"),CComVariant(pObj->m_Rating.bExcludeLegalLoadLaneLoading));
      pSave->EndUnit(); // LegalRoutineRating

      pSave->BeginUnit(_T("LegalSpecialRating"),5.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Special]));
      pSave->put_Property(_T("DC_StrengthI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("DW_StrengthI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("CR_StrengthI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("SH_StrengthI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("RE_StrengthI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("PS_StrengthI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("LL_StrengthI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalSpecial]));
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalSpecial]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].bLimitStress)); // added in version 5
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].fMax)); // added in version 5
      }
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Special]));
      pSave->put_Property(_T("RateForStress"),CComVariant(pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Special]));
      pSave->EndUnit(); // LegalSpecialRating

      // added in version 2
      pSave->BeginUnit(_T("LegalEmergencyRating"), 5.0);
      pSave->put_Property(_T("Enabled"), CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Emergency]));
      pSave->put_Property(_T("DC_StrengthI"), CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("DW_StrengthI"), CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("CR_StrengthI"), CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("SH_StrengthI"), CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("RE_StrengthI"), CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("PS_StrengthI"), CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("LL_StrengthI"), CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalEmergency]));
      pSave->put_Property(_T("DC_ServiceIII"), CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("DW_ServiceIII"), CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("CR_ServiceIII"), CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("SH_ServiceIII"), CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("RE_ServiceIII"), CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("PS_ServiceIII"), CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("LL_ServiceIII"), CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalEmergency]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].bLimitStress)); // added in version 5
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].fMax)); // added in version 5
      }
      pSave->put_Property(_T("RateForShear"), CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Emergency]));
      pSave->put_Property(_T("RateForStress"), CComVariant(pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Emergency]));
      pSave->EndUnit(); // LegalEmergencyRating

      pSave->BeginUnit(_T("PermitRoutineRating"),6.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrPermit_Routine]));
      pSave->put_Property(_T("DC_StrengthII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("DW_StrengthII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("CR_StrengthII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("SH_StrengthII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("RE_StrengthII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("PS_StrengthII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("LL_StrengthII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine]));
      pSave->put_Property(_T("DC_ServiceI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("DW_ServiceI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("CR_ServiceI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("SH_ServiceI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("RE_ServiceI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("PS_ServiceI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitRoutine]));
      pSave->put_Property(_T("LL_ServiceI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine]));

      // Added in version 5
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitRoutine]));
      pSave->put_Property(_T("CheckYieldStress"),CComVariant(pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Routine]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].bLimitStress)); // added in version 6
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].fMax)); // added in version 6
      }
      // End of added in version 5

      pSave->put_Property(_T("AllowableYieldStressCoefficient"),CComVariant(pObj->m_Rating.AllowableYieldStressCoefficient));
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrPermit_Routine]));
      pSave->put_Property(_T("RateForStress"),CComVariant(pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Routine]));
      pSave->EndUnit(); // PermitRoutineRating

      pSave->BeginUnit(_T("PermitSpecialRating"),6.0);
      pSave->put_Property(_T("Enabled"),CComVariant(pObj->m_Rating.bEnableRating[pgsTypes::lrPermit_Special]));
      pSave->put_Property(_T("DC_StrengthII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("DW_StrengthII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("CR_StrengthII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("SH_StrengthII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("RE_StrengthII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("PS_StrengthII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("LL_StrengthII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]));
      pSave->put_Property(_T("DC_ServiceI"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("DW_ServiceI"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("CR_ServiceI"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("SH_ServiceI"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("RE_ServiceI"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("PS_ServiceI"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitSpecial]));
      pSave->put_Property(_T("LL_ServiceI"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]));


      // Added in version 5
      pSave->put_Property(_T("DC_ServiceIII"),CComVariant(pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("DW_ServiceIII"),CComVariant(pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("CR_ServiceIII"),CComVariant(pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("SH_ServiceIII"),CComVariant(pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("RE_ServiceIII"),CComVariant(pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("PS_ServiceIII"),CComVariant(pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("LL_ServiceIII"),CComVariant(pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitSpecial]));
      pSave->put_Property(_T("CheckYieldStress"),CComVariant(pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Special]));
      pSave->put_Property(_T("AllowableTensionCoefficient"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].coefficient));
      pSave->put_Property(_T("LimitTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].bLimitStress)); // added in version 6
      if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].bLimitStress)
      {
         pSave->put_Property(_T("MaxTensionStress"), CComVariant(pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].fMax)); // added in version 6
      }
      // End of added in version 5

      pSave->put_Property(_T("SpecialPermitType"),CComVariant(pObj->m_Rating.SpecialPermitType));
      pSave->put_Property(_T("RateForShear"),CComVariant(pObj->m_Rating.bRateForShear[pgsTypes::lrPermit_Special]));
      pSave->put_Property(_T("RateForStress"),CComVariant(pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Special]));
      pSave->EndUnit(); // PermitSpecialRating

      pSave->EndUnit();
   }
   else
   {
      // it is OK if this fails... older versions files don't have this data block
      if (!FAILED(pLoad->BeginUnit(_T("RatingSpecification"))) )
      {
         Float64 top_version;

         pLoad->get_Version(&top_version);

         CComVariant var;
         var.vt = VT_BSTR;
         hr = pLoad->get_Property(_T("Name"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Rating.Name = OLE2T(var.bstrVal);

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("SystemFactorFlexure"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Rating.SystemFactorFlexure = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("SystemFactorShear"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Rating.SystemFactorShear = var.dblVal;

         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("ADTT"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Rating.ADTT = var.iVal;

         var.vt = VT_BOOL;
         hr = pLoad->get_Property(_T("IncludePedestrianLiveLoad"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_Rating.bIncludePedestrianLiveLoad = (var.boolVal == VARIANT_TRUE ? true : false);

         //////////////////////////////////////////////////////
         {
         pLoad->BeginUnit(_T("DesignInventoryRating"));

         Float64 version;
         pLoad->get_Version(&version);

         /////////////////////////////
         // NOTE
         // Version 1 of all of these data blocks stored the data incorrectly. For example, the DC load factor for
         // StrengthI_Inventory rating was stored in m_Rating.gDC[IndexFromLimitState(pgsTypes::StrengthI_Inventory)]. However,
         // when the data was written to the storage stream, the data from m_Rating.gDC[pgsTypes::StrengthI_Inventory] was used. 
         // The data written to the storage stream should have been m_Rating.gDC[0], but instead it was m_Rating.gDC[6].
         //
         // All data written for the limit state of pgsTypes::ServiceIII_LegalRoutine and higher (greater enum value)
         // went past the end of the array and is invalid
         //
         // So that we don't have this problem again, the size of m_Rating.gDC, m_Rating.gDW, and m_Rating.gLL changed from 12 to the size of the
         // pgsTypes::LimitState enum (pgsTypes::LimitStateCount). When data is restored from file, it is put in the array
         // at m_Rating.gDC[limitState].
         //
         // To restore the incorrectly stored data exactly as it was when it was stored, an indexOffset is added to limitState enum value.
         // This will put the data back the way it was when it was stored. The length of the arrays
         // were 12 at the time. Anything with an index of less that 6 is lost. Anything stored using pgsTypes::ServiceIII_LegalRoutine
         // and higher, is invalid and will be ignored when restored from file.
         IndexType indexOffset = 0;
         if ( version < 2.0 )
         {
            indexOffset = (IndexType)pgsTypes::StrengthI_Inventory;
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrDesign_Inventory] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthI"),&var);
         pObj->m_Rating.gDC[pgsTypes::StrengthI_Inventory+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthI"),&var);
         pObj->m_Rating.gDW[pgsTypes::StrengthI_Inventory+indexOffset] = var.dblVal;

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthI"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthI_Inventory] = var.dblVal; // don't add indexOffset here because this data didn't exist in version 1

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthI"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthI_Inventory] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthI"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthI_Inventory] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthI"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthI_Inventory] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthI"),&var);
         pObj->m_Rating.gLL[pgsTypes::StrengthI_Inventory+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
         pObj->m_Rating.gDC[pgsTypes::ServiceIII_Inventory+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
         pObj->m_Rating.gDW[pgsTypes::ServiceIII_Inventory+indexOffset] = var.dblVal;

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_Inventory] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_Inventory] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceIII_Inventory] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_Inventory] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
         pObj->m_Rating.gLL[pgsTypes::ServiceIII_Inventory+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
         pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].coefficient = var.dblVal;
         if (4 < version)
         {
            // added in version 5
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
            if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].bLimitStress)
            {
               var.vt = VT_R8;
               WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Inventory].fMax = var.dblVal;
            }
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrDesign_Inventory] = (var.boolVal == VARIANT_TRUE ? true : false);

         pLoad->EndUnit(); // DesignInventoryRating
         }
         //////////////////////////////////////////////////////

         //////////////////////////////////////////////////////
         {
         Float64 version;

         pLoad->BeginUnit(_T("DesignOperatingRating"));
         pLoad->get_Version(&version);

         IndexType indexOffset = 0;
         if ( version < 2.0 )
         {
            indexOffset = (IndexType)pgsTypes::StrengthI_Inventory;
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrDesign_Operating] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthI"),&var);
         pObj->m_Rating.gDC[pgsTypes::StrengthI_Operating+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthI"),&var);
         pObj->m_Rating.gDW[pgsTypes::StrengthI_Operating+indexOffset] = var.dblVal;

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthI"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthI_Operating] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthI"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthI_Operating] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthI"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthI_Operating] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthI"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthI_Operating] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthI"),&var);
         pObj->m_Rating.gLL[pgsTypes::StrengthI_Operating+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
         pObj->m_Rating.gDC[pgsTypes::ServiceIII_Operating+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
         pObj->m_Rating.gDW[pgsTypes::ServiceIII_Operating+indexOffset] = var.dblVal;

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_Operating] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_Operating] = var.dblVal;

            if ( 3 < version ) 
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceIII_Operating] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_Operating] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
         pObj->m_Rating.gLL[pgsTypes::ServiceIII_Operating+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
         pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].coefficient = var.dblVal;
         if (4 < version)
         {
            // added in version 5
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
            if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].bLimitStress)
            {
               var.vt = VT_R8;
               WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrDesign_Operating].fMax = var.dblVal;
            }
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrDesign_Operating] = (var.boolVal == VARIANT_TRUE ? true : false);

         pLoad->EndUnit(); // DesignOperatingRating
         }
         //////////////////////////////////////////////////////

         //////////////////////////////////////////////////////
         {
         Float64 version;

         pLoad->BeginUnit(_T("LegalRoutineRating"));

         pLoad->get_Version(&version);

         IndexType indexOffset = 0;
         if ( version < 2.0 )
         {
            indexOffset = (IndexType)pgsTypes::StrengthI_Inventory;
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthI"),&var);
         pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalRoutine+indexOffset] = var.dblVal;

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthI"),&var);
         pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalRoutine+indexOffset] = var.dblVal;

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthI"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthI"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalRoutine] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthI"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalRoutine] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthI"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthI"),&var);
         pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalRoutine+indexOffset] = var.dblVal;

         // from this point forward, all stored values for m_Rating.gDC, m_bDW, and m_Rating.gLL are invalid
         // if version less than 2 (if 1 < version, then the value is good)
         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
         pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].coefficient = var.dblVal;
         if (4 < version)
         {
            // added in version 5
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
            if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].bLimitStress)
            {
               var.vt = VT_R8;
               WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Routine].fMax = var.dblVal;
            }
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);

         WBFL::Tools::ReadRequired(pLoad, _T("RateForStress"),&var);
         pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);

         WBFL::Tools::ReadRequired(pLoad, _T("ExcludeLegalLoadLaneLoading"),&var);
         pObj->m_Rating.bExcludeLegalLoadLaneLoading = (var.boolVal == VARIANT_TRUE ? true : false);

         pLoad->EndUnit(); // LegalRoutineRating
         }
         //////////////////////////////////////////////////////

         //////////////////////////////////////////////////////
         {
         Float64 version;

         pLoad->BeginUnit(_T("LegalSpecialRating"));

         pLoad->get_Version(&version);

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Special] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthI"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthI"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthI"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthI"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
         pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].coefficient = var.dblVal;
         if (4 < version)
         {
            // added in version 5
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
            if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].bLimitStress)
            {
               var.vt = VT_R8;
               WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Special].fMax = var.dblVal;
            }
         }

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Special] = (var.boolVal == VARIANT_TRUE ? true : false);

         WBFL::Tools::ReadRequired(pLoad, _T("RateForStress"),&var);
         pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Special] = (var.boolVal == VARIANT_TRUE ? true : false);

         pLoad->EndUnit(); // LegalSpecialRating
         }
         //////////////////////////////////////////////////////

         if (1 < top_version)
         {
            // added in top_version 2
            //////////////////////////////////////////////////////
            {
               pLoad->BeginUnit(_T("LegalEmergencyRating"));

               Float64 version;
               pLoad->get_Version(&version);

               var.vt = VT_BOOL;
               WBFL::Tools::ReadRequired(pLoad, _T("Enabled"), &var);
               pObj->m_Rating.bEnableRating[pgsTypes::lrLegal_Emergency] = (var.boolVal == VARIANT_TRUE ? true : false);

               var.vt = VT_R8;
               WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthI"), &var);
               pObj->m_Rating.gDC[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthI"), &var);
               pObj->m_Rating.gDW[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthI"), &var);
               pObj->m_Rating.gCR[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthI"), &var);
               pObj->m_Rating.gSH[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthI"), &var);
               pObj->m_Rating.gRE[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthI"), &var);
               pObj->m_Rating.gPS[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthI"), &var);
               pObj->m_Rating.gLL[pgsTypes::StrengthI_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"), &var);
               pObj->m_Rating.gDC[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"), &var);
               pObj->m_Rating.gDW[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"), &var);
               pObj->m_Rating.gCR[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"), &var);
               pObj->m_Rating.gSH[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"), &var);
               pObj->m_Rating.gRE[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"), &var);
               pObj->m_Rating.gPS[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"), &var);
               pObj->m_Rating.gLL[pgsTypes::ServiceIII_LegalEmergency] = var.dblVal;

               WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].coefficient = var.dblVal;
               if (4 < version)
               {
                  // added in version 5
                  var.vt = VT_BOOL;
                  WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
                  pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
                  if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].bLimitStress)
                  {
                     var.vt = VT_R8;
                     WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
                     pObj->m_Rating.AllowableTensileStress[pgsTypes::lrLegal_Emergency].fMax = var.dblVal;
                  }
               }

               var.vt = VT_BOOL;
               WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"), &var);
               pObj->m_Rating.bRateForShear[pgsTypes::lrLegal_Emergency] = (var.boolVal == VARIANT_TRUE ? true : false);

               WBFL::Tools::ReadRequired(pLoad, _T("RateForStress"), &var);
               pObj->m_Rating.bRateForStress[pgsTypes::lrLegal_Emergency] = (var.boolVal == VARIANT_TRUE ? true : false);

               pLoad->EndUnit(); // LegalEmergencyRating
            }
            //////////////////////////////////////////////////////
         }

         //////////////////////////////////////////////////////
         {
         Float64 version;

         pLoad->BeginUnit(_T("PermitRoutineRating"));

         pLoad->get_Version(&version);

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrPermit_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthII"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthII"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthII"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthII"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceI"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceI"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceI"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceI"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine] = var.dblVal;
         }

         if ( 4 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
            pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
            pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
            pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
            pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitRoutine] = var.dblVal;
         
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("CheckYieldStress"),&var);
            pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);

            var.vt = VT_R8;
            WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].coefficient = var.dblVal;
            if (5 < version)
            {
               // added in version 6
               var.vt = VT_BOOL;
               WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
               if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].bLimitStress)
               {
                  var.vt = VT_R8;
                  WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
                  pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Routine].fMax = var.dblVal;
               }
            }
         }

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("AllowableYieldStressCoefficient"),&var);
         pObj->m_Rating.AllowableYieldStressCoefficient = var.dblVal;

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrPermit_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);
         
         WBFL::Tools::ReadRequired(pLoad, _T("RateForStress"),&var);
         pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Routine] = (var.boolVal == VARIANT_TRUE ? true : false);
         if ( version < 5 )
         {
            // prior to version 5, the yield stress check was stored with the RateForStress tag
            // it moved to the CheckYieldStress tag in version 5. Make the adjustment here
            pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Routine] = pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Routine];
            pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Routine] = false;
         }

         pLoad->EndUnit(); // PermitRoutineRating
         }
         //////////////////////////////////////////////////////

         //////////////////////////////////////////////////////
         {
         Float64 version;

         pLoad->BeginUnit(_T("PermitSpecialRating"));

         pLoad->get_Version(&version);

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("Enabled"),&var);
         pObj->m_Rating.bEnableRating[pgsTypes::lrPermit_Special] = (var.boolVal == VARIANT_TRUE ? true : false);

         var.vt = VT_R8;
         WBFL::Tools::ReadRequired(pLoad, _T("DC_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_StrengthII"),&var);
            pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_StrengthII"),&var);
            pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_StrengthII"),&var);
               pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_StrengthII"),&var);
            pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_StrengthII"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;
         }

         if ( 2 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceI"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceI"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;

            if ( 3 < version )
            {
               WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceI"),&var);
               pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;
            }

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceI"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;
         }

         WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceI"),&var);
         if (1 < version)
         {
            pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial] = var.dblVal;
         }


         if ( 4 < version )
         {
            WBFL::Tools::ReadRequired(pLoad, _T("DC_ServiceIII"),&var);
            pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("DW_ServiceIII"),&var);
            pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("CR_ServiceIII"),&var);
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("SH_ServiceIII"),&var);
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("RE_ServiceIII"),&var);
            pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("PS_ServiceIII"),&var);
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;

            WBFL::Tools::ReadRequired(pLoad, _T("LL_ServiceIII"),&var);
            pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitSpecial] = var.dblVal;
         
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("CheckYieldStress"),&var);
            pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Special] = (var.boolVal == VARIANT_TRUE ? true : false);

            var.vt = VT_R8;
            WBFL::Tools::ReadRequired(pLoad, _T("AllowableTensionCoefficient"),&var);
            pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].coefficient = var.dblVal;
            if (5 < version)
            {
               // added in version 6
               var.vt = VT_BOOL;
               WBFL::Tools::ReadRequired(pLoad, _T("LimitTensionStress"), &var);
               pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].bLimitStress = (var.boolVal == VARIANT_TRUE ? true : false);
               if (pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].bLimitStress)
               {
                  var.vt = VT_R8;
                  WBFL::Tools::ReadRequired(pLoad, _T("MaxTensionStress"), &var);
                  pObj->m_Rating.AllowableTensileStress[pgsTypes::lrPermit_Special].fMax = var.dblVal;
               }
            }
         }

         var.vt = VT_I4;
         WBFL::Tools::ReadRequired(pLoad, _T("SpecialPermitType"),&var);
         pObj->m_Rating.SpecialPermitType = (pgsTypes::SpecialPermitType)var.lVal;

         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("RateForShear"),&var);
         pObj->m_Rating.bRateForShear[pgsTypes::lrPermit_Special] = (var.boolVal == VARIANT_TRUE ? true : false);
         
         WBFL::Tools::ReadRequired(pLoad, _T("RateForStress"),&var);
         pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Special] = (var.boolVal == VARIANT_TRUE ? true : false);
         if ( version < 5 )
         {
            // prior to version 5, the yield stress check was stored with the RateForStress tag
            // it moved to the CheckYieldStress tag in version 5. Make the adjustment here
            pObj->m_Rating.bCheckYieldStress[pgsTypes::lrPermit_Special] = pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Special];
            pObj->m_Rating.bRateForStress[pgsTypes::lrPermit_Special] = false;
         }

         pLoad->EndUnit(); // PermitSpecialRating

         if ( version < 2 )
         {
            // The bug in storing/reading load factors from data block version 1, described above, wrote out bad data for the PermitSpecial cases
            // This data was never accessed in PGSuper v 2.9.x and earlier so it was never an issue. However, the data is accessed in v3.0.x and later.
            // So that we don't have bad data, copy the data from the PermitRoute cases. 
            pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gDC[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gDW[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gCR[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gSH[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gRE[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gPS[pgsTypes::StrengthII_PermitRoutine];
            pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial] = pObj->m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine];

            pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gDC[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gDW[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gCR[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gSH[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gRE[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gPS[pgsTypes::ServiceI_PermitRoutine];
            pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial] = pObj->m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine];

            pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gDC[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gDW[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gCR[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gSH[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gRE[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gPS[pgsTypes::ServiceIII_PermitRoutine];
            pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitSpecial] = pObj->m_Rating.gLL[pgsTypes::ServiceIII_PermitRoutine];
         }

         }
         //////////////////////////////////////////////////////

         pLoad->EndUnit();
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::UnitModeProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   // The EAFDocProxy agent should be persisting this value since it is responsible for it
   // However, it would really mess up all of the existing PGSuper files.
   // It is just easier to persist it here.
   GET_IFACE2(pObj->m_pBroker,IEAFDisplayUnits,pDisplayUnits);
   WBFL::EAF::UnitMode unitMode;

   HRESULT hr = S_OK;
   if ( pSave )
   {
      unitMode = pDisplayUnits->GetUnitMode();
      hr = pSave->put_Property(_T("Units"),CComVariant(+unitMode));
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      WBFL::EAF::UnitMode unitMode;
      CComVariant var;
      var.vt = VT_I4;
      hr = pLoad->get_Property(_T("Units"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }

      unitMode = (WBFL::EAF::UnitMode)(var.iVal);
      pDisplayUnits->SetUnitMode(unitMode);
   }

   return hr;
}

HRESULT CProjectAgentImp::InputRuleSetProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      // A project that came with problems keeps the number it came with until they are corrected, so the file can be opened again
      const bool bHasErrors = pObj->m_Edits.GetValidationReport().HasErrors();
      return pSave->put_Property(_T("InputRuleSet"),CComVariant(bHasErrors ? pObj->m_InputRuleSet : PGS::InputRuleSet::Current)); // added in ProjectSettings version 2
   }

   pObj->m_InputRuleSet = PGS::InputRuleSet::None;

   Float64 version;
   pLoad->get_Version(&version);
   if ( 1 < version )
   {
      // added in ProjectSettings version 2
      CComVariant var;
      var.vt = VT_UI4;
      HRESULT hr = pLoad->get_Property(_T("InputRuleSet"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }
      pObj->m_InputRuleSet = var.ulVal;
   }
   return S_OK;
}

HRESULT CProjectAgentImp::AlignmentProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;

   if ( pSave )
   {
      // Save the alignment data
      hr = pSave->BeginUnit(_T("AlignmentData"),6.0);
      if ( FAILED(hr) )
      {
         return hr;
      }

// eliminated in version 4
//      hr = pSave->put_Property(_T("AlignmentOffset"),CComVariant(pObj->m_AlignmentOffset));
//      if ( FAILED(hr) )
//         return hr;

      // added in version 6
      hr = pSave->put_Property(_T("Name"), CComVariant(pObj->m_AlignmentData2.Name.c_str()));
      if (FAILED(hr))
      {
         return hr;
      }

      // added in version 5
      hr = pSave->put_Property(_T("RefStation"),CComVariant(pObj->m_AlignmentData2.RefStation));
      if ( FAILED(hr) )
      {
         return hr;
      }
      
      // added in version 5
      hr = pSave->put_Property(_T("RefPointNorthing"),CComVariant(pObj->m_AlignmentData2.yRefPoint));
      if ( FAILED(hr) )
      {
         return hr;
      }
      
      // added in version 5
      hr = pSave->put_Property(_T("RefPointEasting"),CComVariant(pObj->m_AlignmentData2.xRefPoint));
      if ( FAILED(hr) )
      {
         return hr;
      }


      hr = pSave->put_Property(_T("Direction"),CComVariant(pObj->m_AlignmentData2.Direction));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("HorzCurveCount"),CComVariant((long)pObj->m_AlignmentData2.CompoundCurves.size()));
      if ( FAILED(hr) )
      {
         return hr;
      }

      std::vector<CompoundCurveData>::iterator iter;
      for ( iter = pObj->m_AlignmentData2.CompoundCurves.begin(); iter != pObj->m_AlignmentData2.CompoundCurves.end(); iter++ )
      {
         CompoundCurveData& hc = *iter;

         hr = pSave->BeginUnit(_T("HorzCurveData"),2.0);
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("PIStation"),CComVariant(hc.PIStation));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("FwdTangent"),CComVariant(hc.FwdTangent));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("Radius"),CComVariant(hc.Radius));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("EntrySpiral"),CComVariant(hc.EntrySpiral));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("ExitSpiral"),CComVariant(hc.ExitSpiral));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("FwdTangentIsBearing"),CComVariant(hc.bFwdTangent));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }

      hr = pSave->EndUnit();
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      CComVariant var;

      bool bConvert = false;

      // If BeginUnit fails then this file was created before the unit was added
      // If this is the case, the Direction and Tangents need to be converted
      hr = pLoad->BeginUnit(_T("AlignmentData"));
      if ( FAILED(hr) )
      {
         bConvert = true; 
      }

      Float64 version;
      pLoad->get_Version(&version);
      if (5 < version)
      {
         // added in version 6
         var.vt = VT_BSTR;
         hr = pLoad->get_Property(_T("Name"), &var);
         if (FAILED(hr))
         {
            return hr;
         }

         pObj->m_AlignmentData2.Name = var.bstrVal;
      }

      if ( version < 2 )
      {
         // version 1 style data... read the data and hold in local variables
         pObj->m_AlignmentOffset_Temp = 0;
         pObj->m_bUseTempAlignmentOffset = true;
      }
      else if ( version < 4 )
      {
         // alignment offset was eliminated in version 4
         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("AlignmentOffset"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_AlignmentOffset_Temp = var.dblVal;
         pObj->m_bUseTempAlignmentOffset = true;
      }
      else
      {
         // alignment offset is pier by pier and doesn't need to be updated at the end of loading
         pObj->m_bUseTempAlignmentOffset = false;
      }
    
       if ( version < 3 )
       {
         var.vt = VT_I2;
         hr = pLoad->get_Property(_T("AlignmentMethod"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Int16 method = var.iVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("AlignmentDirection"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Direction = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("FwdTangent"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 FwdTangent = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("BkTangent"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 BkTangent = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Radius"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Radius = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("PIStation"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 PIStation = var.dblVal;

         if ( !bConvert )
         {
            // Don't need to convert, so don't need to call EndUnit
            hr = pLoad->EndUnit();
            if ( FAILED(hr) )
            {
               return hr;
            }
         }

         if (bConvert)
         {
            // Need to do a coordinate transformation for the directions
            // Before 1.1... 0.0 was due north and increased clockwise
            // 1.1 and later... 0.0 is due east and increases counter-clockwise

            Direction = PI_OVER_2 - Direction;
            Direction = IsZero(Direction) ? 0 : Direction;
            if (Direction < 0)
            {
               Direction += TWO_PI;
            }

            FwdTangent = PI_OVER_2 - FwdTangent;
            FwdTangent = IsZero(FwdTangent) ? 0 : FwdTangent;
            if (FwdTangent < 0)
            {
               FwdTangent += TWO_PI;
            }

            BkTangent = PI_OVER_2 - BkTangent;
            BkTangent = IsZero(BkTangent) ? 0 : BkTangent;
            if (BkTangent < 0)
            {
               BkTangent += TWO_PI;
            }
         }

         // now, store the data in the current data structures
         if ( method == ALIGN_STRAIGHT )
         {
            pObj->m_AlignmentData2.Direction = Direction;
            pObj->m_AlignmentData2.CompoundCurves.clear();
         }
         else
         {
            ATLASSERT( method == ALIGN_CURVE );
            pObj->m_AlignmentData2.Direction = BkTangent;
            
            CompoundCurveData hc;
            hc.PIStation = PIStation;
            hc.Radius = Radius;
            hc.FwdTangent = FwdTangent;
            hc.EntrySpiral = 0;
            hc.ExitSpiral = 0;
            pObj->m_AlignmentData2.CompoundCurves.push_back(hc);
         }
      }
      else
      {
         if ( 5 <= version )
         {
            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("RefStation"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            pObj->m_AlignmentData2.RefStation = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("RefPointNorthing"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            pObj->m_AlignmentData2.yRefPoint = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("RefPointEasting"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            pObj->m_AlignmentData2.xRefPoint = var.dblVal;
         }

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Direction"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         pObj->m_AlignmentData2.Direction = var.dblVal;
         pObj->m_AlignmentData2.Direction = IsZero(pObj->m_AlignmentData2.Direction) ? 0 : pObj->m_AlignmentData2.Direction;

         var.vt = VT_I4;
         hr = WBFL::Tools::ReadCount(pLoad, _T("HorzCurveCount"), &var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         int nCurves = var.iVal;

         for ( int c = 0; c < nCurves; c++ )
         {
            CompoundCurveData hc;

            hr = pLoad->BeginUnit(_T("HorzCurveData"));
            if ( FAILED(hr) )
            {
               return hr;
            }

            Float64 hc_version;
            pLoad->get_Version(&hc_version);

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("PIStation"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            hc.PIStation = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("FwdTangent"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            hc.FwdTangent = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("Radius"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            hc.Radius = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("EntrySpiral"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            hc.EntrySpiral = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("ExitSpiral"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            hc.ExitSpiral = var.dblVal;

            if ( 2.0 <= hc_version )
            {
               var.vt = VT_BOOL;
               hr = pLoad->get_Property(_T("FwdTangentIsBearing"),&var);
               if ( FAILED(hr) )
               {
                  return hr;
               }
               hc.bFwdTangent = (var.boolVal == VARIANT_TRUE);
            }
            else
            {
               hc.bFwdTangent = true;
            }


            pObj->m_AlignmentData2.CompoundCurves.push_back(hc);

            hr = pLoad->EndUnit();
            if ( FAILED(hr) )
            {
               return hr;
            }
         }

         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::ProfileProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress>,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;

   if ( pSave )
   {
      hr = pSave->BeginUnit(_T("ProfileData"),1.0);
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("Station"),CComVariant(pObj->m_ProfileData2.Station));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("Elevation"),CComVariant(pObj->m_ProfileData2.Elevation));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("Grade"),CComVariant(pObj->m_ProfileData2.Grade));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("VertCurveCount"),CComVariant((long)pObj->m_ProfileData2.VertCurves.size()));
      if ( FAILED(hr) )
      {
         return hr;
      }

      std::vector<VertCurveData>::iterator iter;
      for ( iter = pObj->m_ProfileData2.VertCurves.begin(); iter != pObj->m_ProfileData2.VertCurves.end(); iter++ )
      {
         VertCurveData& vc = *iter;

         hr = pSave->BeginUnit(_T("VertCurveData"),1.0);
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("PVIStation"),CComVariant(vc.PVIStation));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("L1"),CComVariant(vc.L1));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("L2"),CComVariant(vc.L2));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("ExitGrade"),CComVariant(vc.ExitGrade));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }

      hr = pSave->EndUnit();
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      CComVariant var;

      bool bNewFormat = true;
      hr = pLoad->BeginUnit(_T("ProfileData"));
      if ( FAILED(hr) )
      {
         bNewFormat = false;
      }

      if ( !bNewFormat )
      {
         // read the old data into temporary variables
         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("ProfileMethod"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         long method = var.lVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Station"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Station = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Elevation"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Elevation = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Grade"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Grade = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("G1"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 G1 = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("G2"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 G2 = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("PVIStation"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 PVIStation = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("PVIElevation"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 PVIElevation = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Length"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         Float64 Length = var.dblVal;

         // put into new data structures
         if ( method == PROFILE_STRAIGHT )
         {
            pObj->m_ProfileData2.Station = Station;
            pObj->m_ProfileData2.Elevation = Elevation;
            pObj->m_ProfileData2.Grade = Grade/100;
         }
         else
         {
            ATLASSERT( method == PROFILE_VCURVE );
            pObj->m_ProfileData2.Station = PVIStation;
            pObj->m_ProfileData2.Elevation = PVIElevation;
            pObj->m_ProfileData2.Grade = G1/100;

            VertCurveData vc;
            vc.PVIStation = PVIStation;
            vc.L1 = RoundOff(Length/2,0.001);
            vc.L2 = RoundOff(Length/2,0.001);
            vc.ExitGrade = G2/100;

            pObj->m_ProfileData2.VertCurves.push_back(vc);
         }
      }
      else
      {
         // reading new format
         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Station"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         pObj->m_ProfileData2.Station = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Elevation"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         pObj->m_ProfileData2.Elevation = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Grade"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         pObj->m_ProfileData2.Grade = var.dblVal;

         var.vt = VT_I4;
         hr = WBFL::Tools::ReadCount(pLoad, _T("VertCurveCount"), &var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         long nCurves = var.lVal;

         for ( int v = 0; v < nCurves; v++ )
         {
            VertCurveData vc;

            hr = pLoad->BeginUnit(_T("VertCurveData"));
            if ( FAILED(hr) )
            {
               return hr;
            }

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("PVIStation"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            vc.PVIStation = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("L1"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            vc.L1 = var.dblVal;

            hr = pLoad->get_Property(_T("L2"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            vc.L2 = var.dblVal;

            hr = pLoad->get_Property(_T("ExitGrade"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }
            vc.ExitGrade = var.dblVal;

            pObj->m_ProfileData2.VertCurves.push_back(vc);

            hr = pLoad->EndUnit();
            if ( FAILED(hr) )
            {
               return hr;
            }
         }
      }

      if ( bNewFormat )
      {
         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::SuperelevationProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;

   if ( pSave )
   {
      hr = pSave->BeginUnit(_T("SuperelevationData"),3.0);
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("SlopeMeasure"), CComVariant((long)pObj->m_RoadwaySectionData.slopeMeasure)); // added in version 3
      if (FAILED(hr))
      {
         return hr;
      }

      hr = pSave->put_Property(_T("NumberOfSegmentsPerSection"),CComVariant((long)pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("ControllingRidgePointIdx"),CComVariant((long)pObj->m_RoadwaySectionData.AlignmentPointIdx));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pSave->put_Property(_T("ProfileGradePointIdx"), CComVariant((long)pObj->m_RoadwaySectionData.ProfileGradePointIdx)); // added in version 3
      if (FAILED(hr))
      {
         return hr;
      }

      hr = pSave->put_Property(_T("TemplateCount"),CComVariant((long)pObj->m_RoadwaySectionData.RoadwaySectionTemplates.size()));
      if ( FAILED(hr) )
      {
         return hr;
      }

      std::vector<RoadwaySectionTemplate>::iterator iter;
      for ( iter = pObj->m_RoadwaySectionData.RoadwaySectionTemplates.begin(); iter != pObj->m_RoadwaySectionData.RoadwaySectionTemplates.end(); iter++ )
      {
         RoadwaySectionTemplate& rtemplate = *iter;

         hr = pSave->BeginUnit(_T("RoadwaySectionTemplate"),1.0);
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("Station"),CComVariant(rtemplate.Station));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("LeftSlope"),CComVariant(rtemplate.LeftSlope));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("RightSlope"),CComVariant(rtemplate.RightSlope));
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pSave->put_Property(_T("SegmentCount"),CComVariant(rtemplate.SegmentDataVec.size()));
         if ( FAILED(hr) )
         {
            return hr;
         }

         std::vector<RoadwaySegmentData>::iterator iter2;
         for (iter2 = rtemplate.SegmentDataVec.begin(); iter2 != rtemplate.SegmentDataVec.end(); iter2++)
         {
            RoadwaySegmentData& rsegment = *iter2;

            hr = pSave->BeginUnit(_T("RoadwaySegmentData"),1.0);
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = pSave->put_Property(_T("Length"),CComVariant(rsegment.Length));
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = pSave->put_Property(_T("Slope"),CComVariant(rsegment.Slope));
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = pSave->EndUnit();
            if ( FAILED(hr) )
            {
               return hr;
            }
         }

         hr = pSave->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }

      hr = pSave->EndUnit();
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      // Load
      pObj->m_RoadwaySectionData.RoadwaySectionTemplates.clear();

      // We have two older versions to contend with
      bool bNewerFormat = true;
      Float64 superVersion(0.0);
      hr = pLoad->BeginUnit(_T("SuperelevationData"));
      if ( FAILED(hr) )
      {
         bNewerFormat = false;
      }
      else
      {
         // two possible versions of SuperelevationData
         pLoad->get_Version(&superVersion);
      }

      if (!bNewerFormat || superVersion == 1.0)
      {  // Legacy data
         return LoadOldSuperelevationData(bNewerFormat, pLoad, pObj);
      }
      else
      {
         // Load current data
         CComVariant var;

         if (2 < superVersion)
         {
            // added in version 3
            var.vt = VT_I4;
            hr = pLoad->get_Property(_T("SlopeMeasure"), &var);
            if (FAILED(hr))
            {
               return hr;
            }

            pObj->m_RoadwaySectionData.slopeMeasure = (RoadwaySectionData::SlopeMeasure)(var.lVal);
         }

         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("NumberOfSegmentsPerSection"), &var); // checked after the number of templates is known
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection = var.lVal;

         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("ControllingRidgePointIdx"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         pObj->m_RoadwaySectionData.AlignmentPointIdx = var.lVal;

         if (2 < superVersion)
         {
            // added in version 3
            var.vt = VT_I4;
            hr = pLoad->get_Property(_T("ProfileGradePointIdx"), &var);
            if (FAILED(hr))
            {
               return hr;
            }

            pObj->m_RoadwaySectionData.ProfileGradePointIdx = var.lVal;
         }
         else
         {
            pObj->m_RoadwaySectionData.ProfileGradePointIdx = pObj->m_RoadwaySectionData.AlignmentPointIdx;
         }

         var.vt = VT_I4;
         hr = WBFL::Tools::ReadCount(pLoad, _T("TemplateCount"), &var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         Uint64 numTempls = var.lVal;

         auto& section = pObj->m_RoadwaySectionData;
         if (constexpr IndexType maxSegments = 100; section.NumberOfSegmentsPerSection < 2 || maxSegments < section.NumberOfSegmentsPerSection)
         {
            // Some files without templates have the value of memory that wasn't initialized (-858993460), as an old version of the program
            // saved it. There, the numbers aren't used and get their defaults. The templates can't be read without the right number.
            if (0 < numTempls)
            {
               return STRLOAD_E_INVALIDFORMAT;
            }
            const RoadwaySectionData defaults;
            section.NumberOfSegmentsPerSection = defaults.NumberOfSegmentsPerSection;
            section.AlignmentPointIdx = defaults.AlignmentPointIdx;
            section.ProfileGradePointIdx = defaults.ProfileGradePointIdx;
         }

         for ( Uint64 it=0; it<numTempls; it++ )
         {
            hr = pLoad->BeginUnit(_T("RoadwaySectionTemplate"));
            if ( FAILED(hr) )
            {
               return hr;
            }

            RoadwaySectionTemplate rtemplate;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("Station"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }

            rtemplate.Station = var.dblVal;

            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("LeftSlope"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }

            rtemplate.LeftSlope = var.dblVal;

            hr = pLoad->get_Property(_T("RightSlope"),&var);
            if ( FAILED(hr) )
            {
               return hr;
            }

            rtemplate.RightSlope = var.dblVal;

            var.vt = VT_I4;
            hr = WBFL::Tools::ReadCount(pLoad, _T("SegmentCount"), &var);
            if ( FAILED(hr) )
            {
               return hr;
            }

            Uint64 segcnt = var.lVal;

            for (Uint64 iseg=0; iseg<segcnt; iseg++)
            {
               hr = pLoad->BeginUnit(_T("RoadwaySegmentData"));
               if ( FAILED(hr) )
               {
                  return hr;
               }

               RoadwaySegmentData rsegment;

               var.vt = VT_R8;
               hr = pLoad->get_Property(_T("Length"),&var);
               if ( FAILED(hr) )
               {
                  return hr;
               }

               rsegment.Length = var.dblVal;

               var.vt = VT_R8;
               hr = pLoad->get_Property(_T("Slope"),&var);
               if ( FAILED(hr) )
               {
                  return hr;
               }

               rsegment.Slope = var.dblVal;

               hr = pLoad->EndUnit();
               if ( FAILED(hr) )
               {
                  return hr;
               }

               rtemplate.SegmentDataVec.push_back(rsegment);
            }

            hr = pLoad->EndUnit();
            if ( FAILED(hr) )
            {
               return hr;
            }

            pObj->m_RoadwaySectionData.RoadwaySectionTemplates.push_back(rtemplate);
         }

         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::LoadOldSuperelevationData(bool bNewerFormat, IStructuredLoad* pLoad,CProjectAgentImp* pObj) 
{
   // Old data structure used prior to May 2019 used to hold roadway crown data.
   // We will use old code to load older data and convert into new format here
   struct CrownData2
   {
      Float64 Station;
      Float64 Left;
      Float64 Right;
      Float64 CrownPointOffset;

      bool operator==(const CrownData2& other) const
      {
         return (Station == other.Station) &&
                (Left == other.Left) &&
                (Right == other.Right) &&
                (CrownPointOffset == other.CrownPointOffset);
      }
   };

   std::vector<CrownData2> CrownDataVec;

   HRESULT hr;
   CComVariant var;

   if ( !bNewerFormat )
   {
      var.vt = VT_R8;
      hr = pLoad->get_Property(_T("Left"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }
      Float64 left = var.dblVal;

      var.vt = VT_R8;
      hr = pLoad->get_Property(_T("Right"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }
      Float64 right = var.dblVal;

      CrownData2 crown;
      crown.Station = 0;
      crown.Left = left;
      crown.Right = right;
      crown.CrownPointOffset = 0;
      CrownDataVec.push_back(crown);
   }
   else
   {
      var.vt = VT_I4;
      hr = WBFL::Tools::ReadCount(pLoad, _T("SectionCount"), &var);
      if ( FAILED(hr) )
      {
         return hr;
      }
      long nSections = var.lVal;

      for ( long s = 0; s < nSections; s++ )
      {
         CrownData2 super;

         hr = pLoad->BeginUnit(_T("CrownSlope"));
         if ( FAILED(hr) )
         {
            return hr;
         }

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Station"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         super.Station = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Left"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         super.Left = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("Right"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         super.Right = var.dblVal;

         var.vt = VT_R8;
         hr = pLoad->get_Property(_T("CrownPointOffset"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }
         super.CrownPointOffset = var.dblVal;

         CrownDataVec.push_back(super);

         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   if ( bNewerFormat )
   {
      hr = pLoad->EndUnit();
      if ( FAILED(hr) ) 
      {
         return hr;
      }
   }

   // The number of segments we need depends on whether there are crown point offsets.
   // Just store one of the offsets if they exist so we have a default segment length in that direction
   Float64 defaultLeftOffset(0.0), defaultRightOffset(0.0);
   for (auto& cd : CrownDataVec)
   {
      if (IsGT(0.0, cd.CrownPointOffset))
      {
         defaultRightOffset = cd.CrownPointOffset;
      }
      else if (IsLT(cd.CrownPointOffset, 0.0))
      {
         defaultLeftOffset =  abs( cd.CrownPointOffset ); // remove sign
      }
   }

   // At this point we have data loaded into old CrownData2 structure. Now just convert into new format
   // Four possible cases here for dealing with crown point offsets
   if (defaultLeftOffset == 0.0 && defaultRightOffset == 0.0)
   {
      // no crown point offsets
      pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection = 2;
      pObj->m_RoadwaySectionData.AlignmentPointIdx = 1;
      pObj->m_RoadwaySectionData.ProfileGradePointIdx = 1;
      for (auto& cd : CrownDataVec)
      {
         RoadwaySectionTemplate templ;
         templ.Station = cd.Station;
         templ.LeftSlope = cd.Left;
         templ.RightSlope = cd.Right;

         pObj->m_RoadwaySectionData.RoadwaySectionTemplates.push_back(templ);
      }
   }
   else if (defaultLeftOffset != 0.0 && defaultRightOffset == 0.0)
   {
      // only have a left crown offset in list
      pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection = 3;
      pObj->m_RoadwaySectionData.AlignmentPointIdx = 2;
      pObj->m_RoadwaySectionData.ProfileGradePointIdx = 2;
      for (auto& cd : CrownDataVec)
      {
         RoadwaySectionTemplate templ;
         templ.Station = cd.Station;
         templ.LeftSlope = cd.Left;
         templ.RightSlope = cd.Right;

         RoadwaySegmentData sd;
         sd.Slope = -1.0 * cd.Right;
         if (cd.CrownPointOffset != 0.0)
         {
            sd.Length = abs(cd.CrownPointOffset);
         }
         else
         {
            sd.Length = defaultLeftOffset;
         }

         templ.SegmentDataVec.push_back(sd);

         pObj->m_RoadwaySectionData.RoadwaySectionTemplates.push_back(templ);
      }
   }
   else if (defaultLeftOffset == 0.0 && defaultRightOffset != 0.0)
   {
      // only have a right crown offset in list
      pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection = 3;
      pObj->m_RoadwaySectionData.AlignmentPointIdx = 1;
      pObj->m_RoadwaySectionData.ProfileGradePointIdx = 1;
      for (auto& cd : CrownDataVec)
      {
         RoadwaySectionTemplate templ;
         templ.Station = cd.Station;
         templ.LeftSlope = cd.Left;
         templ.RightSlope = cd.Right;

         RoadwaySegmentData sd;
         sd.Slope = -1.0 * cd.Left;
         if (cd.CrownPointOffset != 0.0)
         {
            sd.Length = abs(cd.CrownPointOffset);
         }
         else
         {
            sd.Length = defaultRightOffset;
         }
         templ.SegmentDataVec.push_back(sd);

         pObj->m_RoadwaySectionData.RoadwaySectionTemplates.push_back(templ);
      }
   }
   else 
   {
      // list has both left and right offsets. we need four segments to model this
      pObj->m_RoadwaySectionData.NumberOfSegmentsPerSection = 4;
      pObj->m_RoadwaySectionData.AlignmentPointIdx = 2;
      pObj->m_RoadwaySectionData.ProfileGradePointIdx = 2;
      for (auto& cd : CrownDataVec)
      {
         RoadwaySectionTemplate templ;
         templ.Station = cd.Station;
         templ.LeftSlope = cd.Left;
         templ.RightSlope = cd.Right;

         RoadwaySegmentData sd;
         if (IsZero(cd.CrownPointOffset))
         {
            // crown at center
            // left segment
            sd.Slope = -1.0 * cd.Left;
            sd.Length = defaultLeftOffset;
            templ.SegmentDataVec.push_back(sd);

            // right segment
            sd.Slope = cd.Right;
            sd.Length = defaultRightOffset;
            templ.SegmentDataVec.push_back(sd);
         }
         else if (cd.CrownPointOffset < 0)
         {
            // crown to left
            // left segment
            sd.Slope = -1.0 * cd.Right;
            sd.Length = abs(cd.CrownPointOffset);
            templ.SegmentDataVec.push_back(sd);

            // right segment
            sd.Slope = cd.Right;
            sd.Length = defaultRightOffset;
            templ.SegmentDataVec.push_back(sd);
         }
         else 
         {
            // crown to right
            // left segment
            sd.Slope = cd.Left;
            sd.Length = defaultLeftOffset;
            templ.SegmentDataVec.push_back(sd);

            // right segment
            sd.Slope = -1.0 * cd.Left;
            sd.Length = cd.CrownPointOffset;
            templ.SegmentDataVec.push_back(sd);
         }

         pObj->m_RoadwaySectionData.RoadwaySectionTemplates.push_back(templ);
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::PierDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         pLoad->BeginUnit(_T("Piers"));
         hr = CProjectAgentImp::PierDataProc2(pSave,pLoad,pProgress,pObj);
         pLoad->EndUnit();
      }
   }

   return hr;
}

HRESULT CProjectAgentImp::PierDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      ATLASSERT(false); // should never get here
   }
   else
   {
      Float64 version;
      pLoad->get_Version(&version);

      bool bInputSymmetricalPierConnections = true;

      CComVariant var;
      if ( 2.0 == version )
      {
         // this parameter is only valid for version 2 of this data block
         var.vt = VT_BOOL;
         WBFL::Tools::ReadRequired(pLoad, _T("InputSymmetricalConnections"),&var);
         bInputSymmetricalPierConnections = (var.boolVal == VARIANT_TRUE ? true : false);
      }
      else
      {
         bInputSymmetricalPierConnections = true;
      }

      var.vt = VT_I4;
      hr = WBFL::Tools::ReadCount(pLoad, _T("PierCount"), &var);
      if ( FAILED(hr) )
      {
         return hr;
      }
      
      PierIndexType nPiers = var.lVal;

      CPierData2 firstPier;
      for ( PierIndexType i = 0; i < nPiers; i++ )
      {
         CPierData2 pd;
         if ( FAILED(pd.Load(pLoad,pProgress)) )
         {
            return STRLOAD_E_INVALIDFORMAT;
         }
         
         pd.SetIndex(i);


         if ( i == 0 )
         {
            firstPier = pd;
         }
         else if ( i == 1 )
         {
            CSpanData2 span;
            span.SetIndex(i-1);
            pObj->m_BridgeDescription.CreateFirstSpan(&firstPier,&span,&pd,INVALID_INDEX);
         }
         else
         {
            CSpanData2 span;
            span.SetIndex(i-1);
            pObj->m_BridgeDescription.AppendSpan(&span,&pd,true,INVALID_INDEX);
         }
      }
      
      // make sure that if the first and last pier are marked as continuous, change them to integral
      // continuous is not a valid input for the first and last pier, but bugs in the preview releases
      // made it possible to have this input
      CPierData2* pFirstPier = pObj->m_BridgeDescription.GetPier(0);
      if ( pFirstPier->GetBoundaryConditionType() == pgsTypes::bctContinuousAfterDeck )
      {
         pFirstPier->SetBoundaryConditionType(pgsTypes::bctIntegralAfterDeck );
      }
      else if ( pFirstPier->GetBoundaryConditionType() == pgsTypes::bctContinuousBeforeDeck )
      {
         pFirstPier->SetBoundaryConditionType( pgsTypes::bctIntegralBeforeDeck );
      }


      CPierData2* pLastPier = pObj->m_BridgeDescription.GetPier( pObj->m_BridgeDescription.GetPierCount()-1 );
      if ( pLastPier->GetBoundaryConditionType() == pgsTypes::bctContinuousAfterDeck )
      {
         pLastPier->SetBoundaryConditionType( pgsTypes::bctIntegralAfterDeck );
      }
      else if ( pLastPier->GetBoundaryConditionType() == pgsTypes::bctContinuousBeforeDeck )
      {
         pLastPier->SetBoundaryConditionType( pgsTypes::bctIntegralBeforeDeck );
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::XSectionDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         pLoad->BeginUnit(_T("CrossSection"));
         hr = CProjectAgentImp::XSectionDataProc2(pSave,pLoad,pProgress,pObj);
         pLoad->EndUnit();
      }
   }

   return hr;
}

HRESULT CProjectAgentImp::XSectionDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      ATLASSERT(false); // should never get here
      return E_FAIL;
   }
   else
   {
      CXSectionData xSectionData;
      HRESULT hr = xSectionData.Load( pLoad, pProgress, pObj );
      if ( FAILED(hr) )
      {
         return hr;
      }

      pObj->m_strOldGirderConcreteName = xSectionData.m_strGirderConcreteName;

      pObj->m_BridgeDescription.UseSameNumberOfGirdersInAllGroups(true);
      pObj->m_BridgeDescription.SetGirderCount(xSectionData.GdrLineCount);

      pObj->m_BridgeDescription.UseSameGirderForEntireBridge(true);
      pObj->m_BridgeDescription.SetGirderName(xSectionData.Girder.c_str());

      const GirderLibraryEntry* pGdrEntry = WBFL::Tools::RequireFound(pObj->GetGirderEntry(xSectionData.Girder.c_str()), xSectionData.Girder.c_str());
      auto factory = pGdrEntry->GetBeamFactory();
      pObj->m_BridgeDescription.SetGirderFamilyName( factory->GetGirderFamilyName().c_str() );

      if (factory->IsSupportedBeamSpacing(pgsTypes::sbsUniform) && xSectionData.DeckType != pgsTypes::sdtNone)
      {
         pObj->m_BridgeDescription.SetGirderSpacingType(pgsTypes::sbsUniform);
         pObj->m_BridgeDescription.SetGirderSpacing(xSectionData.GdrSpacing);
         pObj->m_BridgeDescription.SetGirderTopWidth(pgsTypes::twtSymmetric,0.0,0.0);
      }
      else
      {
         const auto converted = RequireSpacing(factory->ConvertBeamSpacing(pGdrEntry->GetDimensions(), pgsTypes::sbsUniform, xSectionData.GdrSpacing));
         pObj->m_BridgeDescription.SetGirderSpacingType(converted.Type);
         pObj->m_BridgeDescription.SetGirderSpacing(converted.Spacing);
         pObj->m_BridgeDescription.SetGirderTopWidth(pgsTypes::twtSymmetric,converted.TopWidth,0.0);
      }

      pObj->m_BridgeDescription.SetMeasurementType(xSectionData.GdrSpacingMeasurement == CXSectionData::Normal ? pgsTypes::NormalToItem : pgsTypes::AlongItem);
      pObj->m_BridgeDescription.SetMeasurementLocation(pgsTypes::AtPierLine);

      if (factory->IsSupportedGirderOrientation(xSectionData.GirderOrientation))
      {
         pObj->m_BridgeDescription.SetGirderOrientation((pgsTypes::GirderOrientationType)xSectionData.GirderOrientation);
      }
      else
      {
         pgsTypes::GirderOrientationType newOrientation = factory->ConvertGirderOrientation(xSectionData.GirderOrientation);
         pObj->m_BridgeDescription.SetGirderOrientation(newOrientation);
      }

      pObj->m_BridgeDescription.SetFillet(xSectionData.Fillet);

      // update the deck data
      CDeckDescription2* pDeck      = pObj->m_BridgeDescription.GetDeckDescription();
      pDeck->DeckRebarData          = xSectionData.DeckRebarData;
      pDeck->SetDeckType( xSectionData.DeckType );
      pDeck->GrossDepth             = xSectionData.GrossDepth;
      pDeck->OverhangEdgeDepth[pgsTypes::stLeft] = xSectionData.OverhangEdgeDepth;
      pDeck->OverhangEdgeDepth[pgsTypes::stRight] = xSectionData.OverhangEdgeDepth;
      pDeck->OverhangTaper[pgsTypes::stLeft] = xSectionData.OverhangTaper;
      pDeck->OverhangTaper[pgsTypes::stRight] = xSectionData.OverhangTaper;
      pDeck->OverlayWeight          = xSectionData.OverlayWeight;
      pDeck->OverlayDensity         = xSectionData.OverlayDensity;
      pDeck->OverlayDepth           = xSectionData.OverlayDepth;
      pDeck->PanelDepth             = xSectionData.PanelDepth;
      pDeck->PanelSupport           = xSectionData.PanelSupport;
      pDeck->SacrificialDepth       = xSectionData.SacrificialDepth;
      pDeck->Concrete.Ec            = xSectionData.SlabEc;
      pDeck->Concrete.Fc            = xSectionData.SlabFc;
      pDeck->Concrete.EcK1          = xSectionData.SlabEcK1;
      pDeck->Concrete.EcK2          = xSectionData.SlabEcK2;
      pDeck->Concrete.CreepK1            = xSectionData.SlabCreepK1;
      pDeck->Concrete.CreepK2            = xSectionData.SlabCreepK2;
      pDeck->Concrete.ShrinkageK1        = xSectionData.SlabShrinkageK1;
      pDeck->Concrete.ShrinkageK2        = xSectionData.SlabShrinkageK2;
      pDeck->Concrete.MaxAggregateSize   = xSectionData.SlabMaxAggregateSize;
      pDeck->Concrete.StrengthDensity    = xSectionData.SlabStrengthDensity;
      pDeck->Concrete.bUserEc            = xSectionData.SlabUserEc;
      pDeck->Concrete.WeightDensity      = xSectionData.SlabWeightDensity;
      pDeck->TransverseConnectivity = xSectionData.TransverseConnectivity;
      pDeck->WearingSurface         = xSectionData.WearingSurface;

      pObj->m_BridgeDescription.SetSlabOffset( xSectionData.SlabOffset );
      pObj->m_BridgeDescription.SetSlabOffsetType( pgsTypes::sotBridge );

      Float64 spacing_width = (xSectionData.GdrLineCount-1)*(xSectionData.GdrSpacing);
      ATLASSERT( xSectionData.GdrSpacingMeasurement == CXSectionData::Normal );
      CDeckPoint point;
      point.LeftEdge  = spacing_width/2 + xSectionData.LeftOverhang;
      point.RightEdge = spacing_width/2 + xSectionData.RightOverhang;
      point.Station = pObj->m_BridgeDescription.GetPier(0)->GetStation();
      point.MeasurementType     = pgsTypes::omtBridge;
      point.LeftTransitionType  = pgsTypes::dptLinear;
      point.RightTransitionType = pgsTypes::dptLinear;
      pDeck->DeckEdgePoints.push_back(point);

      // update the left railing
      CRailingSystem* pLeftRailingSystem = pObj->m_BridgeDescription.GetLeftRailingSystem();
      pLeftRailingSystem->strExteriorRailing = xSectionData.LeftTrafficBarrier;
      pLeftRailingSystem->Concrete = pDeck->Concrete;

      // update the right railing
      CRailingSystem* pRightRailingSystem = pObj->m_BridgeDescription.GetRightRailingSystem();
      pRightRailingSystem->strExteriorRailing = xSectionData.RightTrafficBarrier;
      pRightRailingSystem->Concrete           = pDeck->Concrete;

      pObj->m_BridgeDescription.CopyDown(true,true,true,true,true,true,true);
   }

   return S_OK;
}

HRESULT CProjectAgentImp::BridgeDescriptionProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      HRESULT hr = pObj->m_BridgeDescription.Save( pSave, pProgress );
      if ( FAILED(hr) )
      {
         return hr;
      }
   }
   else
   {
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         return S_OK;
      }

      HRESULT hr = pObj->m_BridgeDescription.Load( pLoad, pProgress );
      if ( FAILED(hr) )
      {
         return hr;
      }

      if ( hr == LOADED_OLD_BRIDGE_TYPE )
      {
         // If the old bridge type was loaded, updated the segment heights to match that of the girder
         // This is the best place to do it because we know both the library and the bridge
         // (NOTE that pGirder->GetGirderLibraryEntry will return nullptr at this point because we haven't linked the two together)
         GroupIndexType nGroups = pObj->m_BridgeDescription.GetGirderGroupCount();
         for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
         {
            CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(grpIdx);
            GirderIndexType nGirders = pGroup->GetGirderCount();
            for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
            {
               CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
               const GirderLibraryEntry* pGdrLibEntry = WBFL::Tools::RequireFound(pObj->m_pLibMgr->GetGirderLibrary().LookupEntry( pGirder->GetGirderName() ), pGirder->GetGirderName());
               SegmentIndexType nSegments = pGirder->GetSegmentCount();
               for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
               {
                  CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);

                  Float64 HgStart = pGdrLibEntry->GetBeamHeight(pgsTypes::metStart);
                  Float64 HgEnd   = pGdrLibEntry->GetBeamHeight(pgsTypes::metEnd);
                  pSegment->SetVariationParameters(pgsTypes::sztLeftPrismatic, 0.0,HgStart,0.0);
                  pSegment->SetVariationParameters(pgsTypes::sztRightPrismatic,0.0,HgEnd,  0.0);
               }
               pGdrLibEntry->Release();
            }
         }
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::PrestressingDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      // reading old format
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         hr = pLoad->BeginUnit(_T("Prestressing"));
         hr = CProjectAgentImp::PrestressingDataProc2(pSave,pLoad,pProgress,pObj);
         pLoad->EndUnit();
      }
   }
   return S_OK;
}

HRESULT CProjectAgentImp::PrestressingDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      ATLASSERT(false); // should never get here
      return E_FAIL;
   }
   else
   {
      // read the girder data in the old format at store in girderData
      std::map<SpanGirderHashType,CGirderData> girderDataMap;

      CComVariant var;
      var.vt = VT_I4;

      HRESULT hr;

      Float64 version;
      pLoad->get_Version(&version);

      // removed at version 3 of data block
      const WBFL::Materials::PsStrand* pStrandMaterial = nullptr;
      if ( version < 3 )
      {
         hr = pLoad->get_Property(_T("PrestressStrandKey"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         Int64 key = var.lVal;
         WBFL::System::SetFlags(key, +WBFL::Materials::PsStrand::Coating::None);

         const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();
         pStrandMaterial = WBFL::Tools::RequireFound(pPool->FindStrand( key ), _T("PrestressStrandKey"));
         ATLASSERT(pStrandMaterial!=0);
      }


      // A bug released in 2.07 can allow files to be saved with more girder data
      // than spans exist. we need to trap this
      SpanIndexType nspans = pObj->m_BridgeDescription.GetSpanCount();

      hr = WBFL::Tools::ReadCount(pLoad, _T("PrestressDataCount"), &var);
      if ( FAILED(hr) )
      {
         return hr;
      }

      int cnt = var.lVal;

      const ConcreteLibraryEntry* pConcreteLibraryEntry = pObj->GetConcreteEntry(pObj->m_strOldGirderConcreteName.c_str());
      for ( int i = 0; i < cnt; i++ )
      {
         HRESULT hr = pLoad->BeginUnit(_T("GirderPrestressData"));
         if ( FAILED(hr) )
         {
            return hr;
         }

         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("Span"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }
         
         SpanIndexType span = var.iVal;

         hr = pLoad->get_Property(_T("Girder"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         GirderIndexType girder = var.iVal;
         SpanGirderHashType hashval = HashSpanGirder(span, girder);

         CGirderData girderData;
         if ( pConcreteLibraryEntry == nullptr )
         {
            WBFL::Tools::ThrowIfLoadFailed(girderData.Load(pLoad,pProgress));
         }
         else
         {
            WBFL::Tools::ThrowIfLoadFailed(girderData.Load( pLoad, pProgress, pConcreteLibraryEntry->GetFc(),
                                                     pConcreteLibraryEntry->GetWeightDensity(),
                                                     pConcreteLibraryEntry->GetStrengthDensity(),
                                                     pConcreteLibraryEntry->GetAggregateSize()));
         }

         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pLoad->EndUnit();
         if ( FAILED(hr) )
         {
            return hr;
         }

         // pStrandMaterial will not be nullptr if this is a pre-version 3 data block
         // in this case, the girderData object does not have a strand material set.
         // Set it now
         if ( pStrandMaterial != 0 )
         {
            ATLASSERT(girderData.Strands.GetStrandMaterial(pgsTypes::Straight)  == 0);
            ATLASSERT(girderData.Strands.GetStrandMaterial(pgsTypes::Harped)    == 0);
            ATLASSERT(girderData.Strands.GetStrandMaterial(pgsTypes::Temporary) == 0);
            girderData.Strands.SetStrandMaterial(pgsTypes::Straight,  pStrandMaterial);
            girderData.Strands.SetStrandMaterial(pgsTypes::Harped,    pStrandMaterial);
            girderData.Strands.SetStrandMaterial(pgsTypes::Temporary, pStrandMaterial);
         }

         if (span<nspans)
         {
            girderDataMap.insert(std::make_pair(hashval, girderData));
         }
         else
         {
            ATLASSERT(false); // file has data for span that doesn't exist
         }
      }

      // put girder data into the bridge description
      CTimelineManager* pTimelineMgr = pObj->m_BridgeDescription.GetTimelineManager();
      const CTimelineEvent* pCastingYardEvent;
      const CTimelineEvent* pGirderPlacementEvent;
      EventIndexType cyEventIdx;
      EventIndexType gpEventIdx;
      VERIFY(pTimelineMgr->FindEvent(_T("Construct Girders, Erect Piers"),&cyEventIdx,&pCastingYardEvent));
      VERIFY(pTimelineMgr->FindEvent(_T("Erect Girders"),&gpEventIdx,&pGirderPlacementEvent));

      std::map<SpanGirderHashType,CGirderData>::iterator iter;
      for ( iter = girderDataMap.begin(); iter != girderDataMap.end(); iter++ )
      {
         SpanGirderHashType hash = (*iter).first;
         CGirderData gdrData = (*iter).second;

         SpanIndexType spanIdx;
         GirderIndexType gdrIdx;
         UnhashSpanGirder(hash,&spanIdx,&gdrIdx);

         CGirderGroupData* pGirderGroup = pObj->m_BridgeDescription.GetGirderGroup(spanIdx);
         CSplicedGirderData* pGirder   = pGirderGroup->GetGirder(gdrIdx);
         CPrecastSegmentData* pSegment = pGirder->GetSegment(0);

         pSegment->HandlingData          = gdrData.HandlingData;
         pSegment->LongitudinalRebarData = gdrData.LongitudinalRebarData;
         pSegment->Material              = gdrData.Material;

         if ( gdrData.m_bUsedShearData2 )
         {
            pSegment->ShearData = gdrData.ShearData2;
         }
         else
         {
            pSegment->ShearData = gdrData.ShearData.Convert();
         }

         pSegment->Strands               = gdrData.Strands;

         pGirder->SetConditionFactor(gdrData.ConditionFactor);
         pGirder->SetConditionFactorType(gdrData.Condition);

         SegmentIDType segID = pSegment->GetID();
         pTimelineMgr->SetSegmentErectionEventByIndex(segID,gpEventIdx);
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::ShearDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      // reading old format
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         hr = pLoad->BeginUnit(_T("Shear"));
         hr = CProjectAgentImp::ShearDataProc2(pSave,pLoad,pProgress,pObj);
         pLoad->EndUnit();
      }
   }
   return S_OK;
}

HRESULT CProjectAgentImp::ShearDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      ATLASSERT(false); // should never get here
      return E_FAIL;
   }
   else
   {
      std::map<SpanGirderHashType, CShearData> shearData;

      CComVariant var;

      Float64 version;
      pLoad->get_Version(&version);

      if (version < 3)
      {
         // version 3 and later... this data member is gone
         // just load it and pretend it doesn't matter
         var.vt = VT_BSTR;

         HRESULT hr = pLoad->get_Property(_T("StirrupMaterial"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         ::SysFreeString( var.bstrVal );
      }

      // A bug released in 2.07 can allow files to be saved with more girder data
      // than spans exist. we need to trap this
      SpanIndexType nspans = pObj->m_BridgeDescription.GetSpanCount();

      var.vt = VT_I4;
      HRESULT hr = WBFL::Tools::ReadCount(pLoad, _T("ShearDataCount"), &var);
      if ( FAILED(hr) )
      {
         return hr;
      }

      int cnt = var.lVal;

      for ( int i = 0; i < cnt; i++ )
      {
         HRESULT hr = pLoad->BeginUnit(_T("GirderShearData"));
         if ( FAILED(hr) )
         {
            return hr;
         }

         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("Span"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         SpanIndexType span = var.iVal;

         hr = pLoad->get_Property(_T("Girder"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         GirderIndexType girder = var.iVal;

         SpanGirderHashType hashval = HashSpanGirder(span, girder);

         CShearData pd;
         CStructuredLoad load( pLoad );
         hr = pd.Load( &load );
         if ( FAILED(hr) )
         {
            return hr;
         }

         if (span < nspans)
         {
            shearData.insert( std::make_pair(hashval, pd) );
         }

         hr = pLoad->EndUnit();// GirderShearData
         if ( FAILED(hr) )
         {
            return hr;
         }
      }

      // put shear data into the bridge description
      std::map<SpanGirderHashType,CShearData>::iterator iter;
      for ( iter = shearData.begin(); iter != shearData.end(); iter++ )
      {
         SpanGirderHashType hash = (*iter).first;
         CShearData shear = (*iter).second;

         SpanIndexType spanIdx;
         GirderIndexType gdrIdx;
         UnhashSpanGirder(hash,&spanIdx,&gdrIdx);

         CGirderGroupData* pGirderGroup = pObj->m_BridgeDescription.GetGirderGroup(spanIdx);
         CSplicedGirderData* pGirder   = pGirderGroup->GetGirder(gdrIdx);
         CPrecastSegmentData* pSegment = pGirder->GetSegment(0);
         pSegment->ShearData = shear.Convert();
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::LongitudinalRebarDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      // reading old format
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         hr = CProjectAgentImp::LongitudinalRebarDataProc2(pSave,pLoad,pProgress,pObj);
      }
   }
   return S_OK;
}

HRESULT CProjectAgentImp::LongitudinalRebarDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      ATLASSERT(false); // should never get here
      return E_FAIL;
   }
   else
   {
      Float64 top_version;
      pLoad->get_TopVersion(&top_version);

      // file version is before we started saving this data... set up some default data and get the heck outta here
      if ( top_version < 1.0 )
      {
         // set values from the library entry
         SpanIndexType nSpans;
         nSpans = pObj->m_BridgeDescription.GetSpanCount();

         for ( SpanIndexType span = 0; span < nSpans; span++ )
         {
            CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(span);
            GirderIndexType nGirders = pGroup->GetGirderCount();

            for ( GirderIndexType gdr = 0; gdr < nGirders; gdr++ )
            {
               // we have to get the girder library entry this way instead of from the bridge
               // description because the library references haven't been set up yet.
               CSplicedGirderData* pGirder = pGroup->GetGirder(gdr);
               LPCTSTR strGirderName = pGirder->GetGirderName();
               const GirderLibraryEntry* pGirderEntry = WBFL::Tools::RequireFound(pObj->GetGirderEntry( strGirderName ), strGirderName);

               CLongitudinalRebarData lrd;
               lrd.CopyGirderEntryData(pGirderEntry);

               CPrecastSegmentData* pSegment = pGirder->GetSegment(0);
               pSegment->LongitudinalRebarData = lrd;
            }
         }
         return S_OK;
      }
      else
      {
         CComVariant var;
         var.vt = VT_BSTR;

         HRESULT hr = pLoad->BeginUnit(_T("LongitudinalRebarData"));
         if ( FAILED(hr) )
         {
            return hr;
         }

         Float64 version;
         pLoad->get_Version(&version);
         if ( version < 2 )
         {
            // version 2 and later... this data member is gone
            // just load it and pretend it doesn't matter
            hr = pLoad->get_Property(_T("LongitudinalRebarMaterial"), &var );
            if ( FAILED(hr) )
            {
               return hr;
            }

            ::SysFreeString( var.bstrVal );
         }


         // A bug released in 2.07 can allow files to be saved with more girder data
         // than spans exist. we need to trap this
         SpanIndexType nspans = pObj->m_BridgeDescription.GetSpanCount();

         var.vt = VT_I4;
         hr = WBFL::Tools::ReadCount(pLoad, _T("LongitudinalRebarDataCount"), &var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         int cnt = var.lVal;

         for ( int i = 0; i < cnt; i++ )
         {
            HRESULT hr = pLoad->BeginUnit(_T("GirderLongitudinalRebarData"));
            if ( FAILED(hr) )
            {
               return hr;
            }

            var.vt = VT_I4;
            hr = pLoad->get_Property(_T("Span"), &var );
            if ( FAILED(hr) )
            {
               return hr;
            }

            SpanIndexType span = var.iVal;

            hr = pLoad->get_Property(_T("Girder"), &var );
            if ( FAILED(hr) )
            {
               return hr;
            }
            
            GirderIndexType girder = var.iVal;

            CLongitudinalRebarData lrd;
            hr = lrd.Load( pLoad, pProgress );
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = pLoad->EndUnit();// GirderLongitudinalRebarData
            if ( FAILED(hr) )
            {
               return hr;
            }

            if (span < nspans)
            {
               CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(span);
               CSplicedGirderData* pGirder = pGroup->GetGirder(girder);
               CPrecastSegmentData* pSegment = pGirder->GetSegment(0);
               pSegment->LongitudinalRebarData = lrd;
            }
         }

         hr = pLoad->EndUnit();// LongitudinalRebarData
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::LoadFactorsProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return pObj->m_LoadFactors.Save(pSave,pProgress);
   }
   else
   {
      Float64 version;
      pLoad->get_Version(&version);
      if ( 3 < version )
      {
         // added in version 4
         return pObj->m_LoadFactors.Load(pLoad,pProgress);
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::LossesProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   if ( pSave )
   {
      pSave->put_Property(_T("UseLumpSumLosses"),CComVariant(pObj->m_Losses.bGeneralLumpSum));
      if ( pObj->m_Losses.bGeneralLumpSum )
      {
         pSave->BeginUnit(_T("LumpSumLosses"),1.0);
         pSave->put_Property(_T("BeforeXferLosses"),              CComVariant(pObj->m_Losses.BeforeXferLosses));
         pSave->put_Property(_T("AfterXferLosses"),               CComVariant(pObj->m_Losses.AfterXferLosses));
         pSave->put_Property(_T("LiftingLosses"),                 CComVariant(pObj->m_Losses.LiftingLosses));
         pSave->put_Property(_T("ShippingLosses"),                CComVariant(pObj->m_Losses.ShippingLosses));
         pSave->put_Property(_T("BeforeTempStrandRemovalLosses"), CComVariant(pObj->m_Losses.BeforeTempStrandRemovalLosses));
         pSave->put_Property(_T("AfterTempStrandRemovalLosses"),  CComVariant(pObj->m_Losses.AfterTempStrandRemovalLosses));
         pSave->put_Property(_T("AfterDeckPlacementLosses"),      CComVariant(pObj->m_Losses.AfterDeckPlacementLosses));
         pSave->put_Property(_T("AfterSIDLLosses"),               CComVariant(pObj->m_Losses.AfterSIDLLosses));
         pSave->put_Property(_T("FinalLosses"),                   CComVariant(pObj->m_Losses.FinalLosses));
         pSave->EndUnit(); // LumSumLosses
      }

      // added in version 6 of ProjectData data block (removed in version 8)
      //pSave->put_Property(_T("IgnoreTimeDependentEffects"),CComVariant(pObj->m_bIgnoreTimeDependentEffects));
      // added in version 8 of ProjectData data block
      pSave->put_Property(_T("IgnoreCreepEffects"),CComVariant(pObj->m_Losses.bIgnoreCreepEffects));
      pSave->put_Property(_T("IgnoreShrinkageEffects"),CComVariant(pObj->m_Losses.bIgnoreShrinkageEffects));
      pSave->put_Property(_T("IgnoreRelaxationEffects"),CComVariant(pObj->m_Losses.bIgnoreRelaxationEffects));

      pSave->BeginUnit(_T("PostTensioning"),1.0);
      pSave->put_Property(_T("AnchorSet"),          CComVariant(pObj->m_Losses.Dset_PT));
      pSave->put_Property(_T("WobbleFriction"),     CComVariant(pObj->m_Losses.WobbleFriction_PT));
      pSave->put_Property(_T("FrictionCoefficient"),CComVariant(pObj->m_Losses.FrictionCoefficient_PT));
      pSave->EndUnit(); // PostTensioning

      pSave->BeginUnit(_T("TemporaryStrandPT"),1.0);
      pSave->put_Property(_T("AnchorSet"),          CComVariant(pObj->m_Losses.Dset_TTS));
      pSave->put_Property(_T("WobbleFriction"),     CComVariant(pObj->m_Losses.WobbleFriction_TTS));
      pSave->put_Property(_T("FrictionCoefficient"),CComVariant(pObj->m_Losses.FrictionCoefficient_TTS));
      pSave->EndUnit(); // TemporaryStrandPT
   }
   else
   {
      CHRException hr;
      try
      {
         Float64 version;
         pLoad->get_Version(&version);
         if ( 4 < version )
         {
            // added in version 5
            CComVariant var;

            var.vt = VT_BOOL;
            hr = pLoad->get_Property(_T("UseLumpSumLosses"),&var);
            pObj->m_Losses.bGeneralLumpSum = (var.boolVal == VARIANT_TRUE ? true : false);
            if ( pObj->m_Losses.bGeneralLumpSum )
            {
               hr = pLoad->BeginUnit(_T("LumpSumLosses"));

               var.vt = VT_R8;
               hr = pLoad->get_Property(_T("BeforeXferLosses"),&var);
               pObj->m_Losses.BeforeXferLosses = var.dblVal;

               hr = pLoad->get_Property(_T("AfterXferLosses"),&var);
               pObj->m_Losses.AfterXferLosses = var.dblVal;

               hr = pLoad->get_Property(_T("LiftingLosses"),&var);
               pObj->m_Losses.LiftingLosses = var.dblVal;

               hr = pLoad->get_Property(_T("ShippingLosses"),&var);
               pObj->m_Losses.ShippingLosses = var.dblVal;

               hr = pLoad->get_Property(_T("BeforeTempStrandRemovalLosses"),&var);
               pObj->m_Losses.BeforeTempStrandRemovalLosses = var.dblVal;

               hr = pLoad->get_Property(_T("AfterTempStrandRemovalLosses"),&var);
               pObj->m_Losses.AfterTempStrandRemovalLosses = var.dblVal;

               hr = pLoad->get_Property(_T("AfterDeckPlacementLosses"),&var);
               pObj->m_Losses.AfterDeckPlacementLosses = var.dblVal;

               hr = pLoad->get_Property(_T("AfterSIDLLosses"),&var);
               pObj->m_Losses.AfterSIDLLosses = var.dblVal;

               hr = pLoad->get_Property(_T("FinalLosses"),&var);
               pObj->m_Losses.FinalLosses = var.dblVal;

               hr = pLoad->EndUnit();
            }

            if ( 6 < version && version < 8 )
            {
               var.vt = VT_BOOL;
               hr = pLoad->get_Property(_T("IgnoreTimeDependentEffects"),&var);
               pObj->m_Losses.bIgnoreCreepEffects = (var.boolVal == VARIANT_TRUE ? true : false);
               pObj->m_Losses.bIgnoreShrinkageEffects = (var.boolVal == VARIANT_TRUE ? true : false);
               pObj->m_Losses.bIgnoreRelaxationEffects = (var.boolVal == VARIANT_TRUE ? true : false);
            }
            else if ( 8 <= version )
            {
               var.vt = VT_BOOL;
               hr = pLoad->get_Property(_T("IgnoreCreepEffects"),&var);
               pObj->m_Losses.bIgnoreCreepEffects = (var.boolVal == VARIANT_TRUE ? true : false);

               hr = pLoad->get_Property(_T("IgnoreShrinkageEffects"),&var);
               pObj->m_Losses.bIgnoreShrinkageEffects = (var.boolVal == VARIANT_TRUE ? true : false);

               hr = pLoad->get_Property(_T("IgnoreRelaxationEffects"),&var);
               pObj->m_Losses.bIgnoreRelaxationEffects = (var.boolVal == VARIANT_TRUE ? true : false);
            }

            hr = pLoad->BeginUnit(_T("PostTensioning"));
            
            var.vt = VT_R8;
            hr = pLoad->get_Property(_T("AnchorSet"),&var);
            pObj->m_Losses.Dset_PT = var.dblVal;

            hr = pLoad->get_Property(_T("WobbleFriction"),&var);
            pObj->m_Losses.WobbleFriction_PT = var.dblVal;

            hr = pLoad->get_Property(_T("FrictionCoefficient"),&var);
            pObj->m_Losses.FrictionCoefficient_PT = var.dblVal;

            hr = pLoad->EndUnit(); // PostTensioning

            // added in version 6
            if ( 5 < version )
            {
               hr = pLoad->BeginUnit(_T("TemporaryStrandPT"));
               
               var.vt = VT_R8;
               hr = pLoad->get_Property(_T("AnchorSet"),&var);
               pObj->m_Losses.Dset_TTS = var.dblVal;

               hr = pLoad->get_Property(_T("WobbleFriction"),&var);
               pObj->m_Losses.WobbleFriction_TTS = var.dblVal;

               hr = pLoad->get_Property(_T("FrictionCoefficient"),&var);
               pObj->m_Losses.FrictionCoefficient_TTS = var.dblVal;

               hr = pLoad->EndUnit(); // TemporaryStrandPT
            }
            else
            {
               pObj->m_Losses.Dset_TTS                = pObj->m_Losses.Dset_PT;
               pObj->m_Losses.WobbleFriction_TTS      = pObj->m_Losses.WobbleFriction_PT;
               pObj->m_Losses.FrictionCoefficient_TTS = pObj->m_Losses.FrictionCoefficient_PT;
            }
         }
      }
      catch (HRESULT)
      {
         ATLASSERT(false);
         THROW_LOAD(InvalidFileFormat,pLoad);
      }
   }

   return S_OK;
}

HRESULT CProjectAgentImp::LiftingAndHaulingDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      // reading old format
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         pLoad->BeginUnit(_T("LiftingAndHauling"));

         CComVariant var;

         Float64 version;
         pLoad->get_Version(&version);

         if ( version < 3 )
         {
            var.vt = VT_I4;
            HRESULT hr = WBFL::Tools::ReadCount(pLoad, _T("LiftingAndHaulingDataCount"), &var);
            if ( FAILED(hr) )
            {
               return hr;
            }

            long count = var.lVal;
            for ( int i = 0; i < count; i++ )
            {
               hr =  LiftingAndHaulingLoadDataProc(pLoad,pProgress,pObj);
               if ( FAILED(hr) )
               {
                  return hr;
               }
            }
         }
         else
         {
            // version 3 and later data blocks... count isn't listed because
            // the number of girders can vary per span
            SpanIndexType nSpans = pObj->m_BridgeDescription.GetSpanCount();
            for ( SpanIndexType spanIdx = 0; spanIdx < nSpans; spanIdx++ )
            {
               CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(spanIdx);
               GirderIndexType nGirders = pGroup->GetGirderCount();
               for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
               {
                  hr =  LiftingAndHaulingLoadDataProc(pLoad,pProgress,pObj);
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }
               }
            }
         }

         pLoad->EndUnit();
      } // end if parentVersion
   } // end if pSave

   return S_OK;
}

HRESULT CProjectAgentImp::LiftingAndHaulingLoadDataProc(IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = pLoad->BeginUnit(_T("LiftingAndHaulingData"));
   if ( FAILED(hr) )
   {
      return hr;
   }

   Float64 version;
   pLoad->get_Version(&version);

   CComVariant var;
   var.ChangeType( VT_I2 );
   hr = pLoad->get_Property(_T("Span"), &var );
   if ( FAILED(hr) )
   {
      return hr;
   }

   SpanIndexType span = var.iVal;

   var.ChangeType( VT_I2 );
   hr = pLoad->get_Property(_T("Girder"), &var );
   if ( FAILED(hr) )
   {
      return hr;
   }

   GirderIndexType girder = var.iVal;

   CHandlingData handlingData;

   if ( version < 1.1 )
   {
      // only 1 lift point and truck support point... use same at each end of girder
      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("LiftingLoopLocation"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.LeftLiftPoint  = var.dblVal;
      handlingData.RightLiftPoint = var.dblVal;

      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("TruckSupportLocation"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.LeadingSupportPoint  = var.dblVal;
      handlingData.TrailingSupportPoint = var.dblVal;

      CGirderGroupData* pGroup       = pObj->m_BridgeDescription.GetGirderGroup(span);
      CSplicedGirderData* pGirder   = pGroup->GetGirder(girder);
      CPrecastSegmentData* pSegment = pGirder->GetSegment(0);
      pSegment->HandlingData = handlingData;
   }
   else
   {
      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("LeftLiftingLoopLocation"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.LeftLiftPoint = var.dblVal;

      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("RightLiftingLoopLocation"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.RightLiftPoint = var.dblVal;

      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("LeadingOverhang"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.LeadingSupportPoint = var.dblVal;

      var.ChangeType( VT_R8 );
      hr = pLoad->get_Property(_T("TrailingOverhang"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      handlingData.TrailingSupportPoint = var.dblVal;

      CGirderGroupData* pGroup       = pObj->m_BridgeDescription.GetGirderGroup(span);
      CSplicedGirderData* pGirder   = pGroup->GetGirder(girder);
      CPrecastSegmentData* pSegment = pGirder->GetSegment(0);
      pSegment->HandlingData = handlingData;
   }

   hr = pLoad->EndUnit();// LiftingAndHaulingData
   if ( FAILED(hr) )
   {
      return hr;
   }

   return S_OK;
}

HRESULT CProjectAgentImp::DistFactorMethodDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      return S_OK; // not saving in this old format
   }
   else
   {
      // reading old format
      Float64 version;
      pLoad->get_Version(&version);
      if ( version <= 1.0 ) // if ProjectData version 1 or less, load the old format, otherwise do nothing
      {
         if ( !FAILED(pLoad->BeginUnit(_T("DistFactorMethodDetails"))) )
         {
            hr = CProjectAgentImp::DistFactorMethodDataProc2(pSave,pLoad,pProgress,pObj);
            pLoad->EndUnit();
         }
      }
   }
   return S_OK;
}

HRESULT CProjectAgentImp::DistFactorMethodDataProc2(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      ATLASSERT(false); // should never get here (not saving in old format)
      return E_FAIL;
   }
   else
   {
      // Direct input was actually provided

      CComVariant var;
      var.vt = VT_BSTR;
      hr = pLoad->get_Property(_T("CalculationMethod"), &var );
      if ( FAILED(hr) )
      {
         return hr;
      }

      _bstr_t bval(var.bstrVal);
      if (bval != _bstr_t(_T("DirectlyInput")))
      {
         return E_FAIL;
      }


      // set up the bridge model
      pObj->m_BridgeDescription.SetDistributionFactorMethod(pgsTypes::DirectlyInput);


      Float64 version;
      pLoad->get_Version(&version);

      if ( version < 1.1 )
      {
         // load data in pre- version 1.1 format
         // Load the old data into temporary variables
         var.vt = VT_R8 ;
         hr = pLoad->get_Property(_T("ShearDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         Float64 V = var.dblVal;

         hr = pLoad->get_Property(_T("MomentDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         Float64 M = var.dblVal;

         hr = pLoad->get_Property(_T("ReactionDistFactor"), &var ); // no longer used 11/4/2019
         if ( FAILED(hr) )
         {
            return hr;
         }

         // Fill up the data structures
         CPierData2* pPier = pObj->m_BridgeDescription.GetPier(0);
         CSpanData2* pSpan;
         do
         {
            pPier->SetLLDFNegMoment(pgsTypes::Interior,pgsTypes::StrengthI,M);
            pPier->SetLLDFNegMoment(pgsTypes::Exterior,pgsTypes::StrengthI,M);
            pPier->SetLLDFNegMoment(pgsTypes::Interior,pgsTypes::FatigueI,M);
            pPier->SetLLDFNegMoment(pgsTypes::Exterior,pgsTypes::FatigueI,M);

            pSpan = pPier->GetNextSpan();
            if ( pSpan )
            {
               pSpan->SetLLDFNegMoment(pgsTypes::Interior,pgsTypes::StrengthI,M);
               pSpan->SetLLDFPosMoment(pgsTypes::Interior,pgsTypes::StrengthI,M);
               pSpan->SetLLDFShear(pgsTypes::Interior,pgsTypes::StrengthI,V);
               pSpan->SetLLDFNegMoment(pgsTypes::Interior,pgsTypes::FatigueI,M);
               pSpan->SetLLDFPosMoment(pgsTypes::Interior,pgsTypes::FatigueI,M);
               pSpan->SetLLDFShear(pgsTypes::Interior,pgsTypes::FatigueI,V);

               pSpan->SetLLDFNegMoment(pgsTypes::Exterior,pgsTypes::StrengthI,M);
               pSpan->SetLLDFPosMoment(pgsTypes::Exterior,pgsTypes::StrengthI,M);
               pSpan->SetLLDFShear(pgsTypes::Exterior,pgsTypes::StrengthI,V);
               pSpan->SetLLDFNegMoment(pgsTypes::Exterior,pgsTypes::FatigueI,M);
               pSpan->SetLLDFPosMoment(pgsTypes::Exterior,pgsTypes::FatigueI,M);
               pSpan->SetLLDFShear(pgsTypes::Exterior,pgsTypes::FatigueI,V);

               pPier = pSpan->GetNextPier();
            }
         } while ( pSpan );
      }
      else if ( 1.1 <= version && version < 2.0 )
      {
         // Load data from 1.1 to pre-version 2.0 format into temporary variables

         Float64 M[2], V[2];

         var.vt = VT_R8 ;
         hr = pLoad->get_Property(_T("IntShearDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         V[pgsTypes::Interior] = var.dblVal;

         hr = pLoad->get_Property(_T("IntMomentDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         M[pgsTypes::Interior] = var.dblVal;

         hr = pLoad->get_Property(_T("IntReactionDistFactor"), &var ); // no longer used
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = pLoad->get_Property(_T("ExtShearDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         V[pgsTypes::Exterior] = var.dblVal;

         hr = pLoad->get_Property(_T("ExtMomentDistFactor"), &var );
         if ( FAILED(hr) )
         {
            return hr;
         }

         M[pgsTypes::Exterior] = var.dblVal;

         hr = pLoad->get_Property(_T("ExtReactionDistFactor"), &var ); // no longer used
         if ( FAILED(hr) )
         {
            return hr;
         }

         // Fill up the data structures
         CPierData2* pPier = pObj->m_BridgeDescription.GetPier(0);
         CSpanData2* pSpan;
         do
         {
            pSpan = pPier->GetNextSpan();
            if ( pSpan )
            {
               CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(pSpan);
               GirderIndexType ngdrs = pGroup->GetGirderCount();

               for ( int ls = 0; ls < 2; ls++ )
               {
                  pgsTypes::LimitState limitState = (ls == 0 ? pgsTypes::StrengthI : pgsTypes::FatigueI);

                  for (GirderIndexType ig=0; ig<ngdrs; ig++)
                  {
                     pgsTypes::GirderLocation type = (ig==0 || ig==ngdrs-1)? pgsTypes::Exterior : pgsTypes::Interior;
                     
                     pPier->SetLLDFNegMoment(type, limitState,M[type]);

                     if ( pSpan )
                     {
                        pSpan->SetLLDFNegMoment(ig,limitState,M[type]);
                        pSpan->SetLLDFPosMoment(ig,limitState,M[type]);
                        pSpan->SetLLDFShear(ig,limitState,V[type]);
                     }
                  }
               }

               pPier = pSpan->GetNextPier();
            }

         } while ( pSpan );
      }
      else
      {
         // load version 2 format
         for (int type = (int)pgsTypes::Interior; type <= (int)pgsTypes::Exterior; type++ )
         {
            CPierData2* pPier = pObj->m_BridgeDescription.GetPier(0);
            CSpanData2* pSpan;

            hr = pLoad->BeginUnit((pgsTypes::GirderLocation)type == pgsTypes::Interior ? _T("InteriorGirders") : _T("ExteriorGirders"));
            if ( FAILED(hr) )
            {
               return hr;
            }

            do
            {
               Float64 pM, nM, V;

               var.vt = VT_R8;
               hr = pLoad->BeginUnit(_T("Pier"));
               if ( FAILED(hr) )
               {
                  return hr;
               }

               hr = pLoad->get_Property(_T("pM"),&var);
               if ( FAILED(hr) )
               {
                  return hr;
               }

               hr = pLoad->get_Property(_T("nM"),&var);
               if ( FAILED(hr) )
               {
                  return hr;
               }

               pPier->SetLLDFNegMoment(type,pgsTypes::StrengthI,var.dblVal);
               pPier->SetLLDFNegMoment(type,pgsTypes::FatigueI, var.dblVal);

               hr = pLoad->get_Property(_T("V"), &var);
               if ( FAILED(hr) )
               {
                  return hr;
               }

               hr = pLoad->get_Property(_T("R"), &var); // no longer used
               if ( FAILED(hr) )
               {
                  return hr;
               }

               pLoad->EndUnit();

               pSpan = pPier->GetNextSpan();

               if ( pSpan )
               {
                  hr = pLoad->BeginUnit(_T("Span"));
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }


                  hr = pLoad->get_Property(_T("pM"),&var);
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }

                  pM = var.dblVal;

                  hr = pLoad->get_Property(_T("nM"),&var);
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }

                  nM = var.dblVal;


                  hr = pLoad->get_Property(_T("V"), &var);
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }

                  V = var.dblVal;

                  hr = pLoad->get_Property(_T("R"), &var); // no longer used
                  if ( FAILED(hr) )
                  {
                     return hr;
                  }

                  // Set for all girders
                  CGirderGroupData* pGroup = pObj->m_BridgeDescription.GetGirderGroup(pSpan);
                  GirderIndexType ngdrs = pGroup->GetGirderCount();
                  for (GirderIndexType ig=0; ig<ngdrs; ig++)
                  {
                     if ((pgsTypes::GirderLocation)type==pgsTypes::Interior && pGroup->IsInteriorGirder(ig) ||
                         (pgsTypes::GirderLocation)type==pgsTypes::Exterior && pGroup->IsExteriorGirder(ig))
                     {
                        pSpan->SetLLDFPosMoment(ig,pgsTypes::StrengthI,pM);
                        pSpan->SetLLDFPosMoment(ig,pgsTypes::FatigueI, pM);
                        pSpan->SetLLDFNegMoment(ig,pgsTypes::StrengthI,nM);
                        pSpan->SetLLDFNegMoment(ig,pgsTypes::FatigueI, nM);
                        pSpan->SetLLDFShear(ig,pgsTypes::StrengthI,V);
                        pSpan->SetLLDFShear(ig,pgsTypes::FatigueI, V);
                     }
                  }

                  pPier = pSpan->GetNextPier();

                  pLoad->EndUnit();
               }
            } while ( pSpan );
            pLoad->EndUnit();
         }
      }
   }

   return hr;
}

HRESULT CProjectAgentImp::UserLoadsDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      pSave->BeginUnit(_T("UserDefinedLoads"),5.0);

      // starting with version 5 of this data block, loads are managed with the CLoadManager
      pObj->m_LoadManager.Save(pSave,pProgress);

      // removed in version 5
      //// starting with version 4 of this data block, the point, distributed, and moment loads save the loading event ID instead of index
      //pObj->SavePointLoads(pSave);
      //pObj->SaveDistributedLoads(pSave);
      //pObj->SaveMomentLoads(pSave);

      pSave->put_Property(_T("ConstructionLoad"),CComVariant(pObj->m_ConstructionLoad));
      
      pSave->EndUnit();
   }
   else
   {
      // only load if the user defined loads are in the project. older versions have none
      if (!FAILED(pLoad->BeginUnit(_T("UserDefinedLoads"))))
      {
         Float64 version;
         pLoad->get_Version(&version);

         hr = pObj->m_LoadManager.Load(pLoad,pProgress);
         if ( FAILED(hr) )
         {
            return hr;
         }

         if ( version < 4 )
         {
            pObj->m_bUpdateUserDefinedLoads = true;
         }

         if ( 3 <= version )
         {
            CComVariant var;
            var.vt = VT_R8;
            WBFL::Tools::ReadRequired(pLoad, _T("ConstructionLoad"),&var);
            pObj->m_ConstructionLoad = var.dblVal;
         }

         hr = pLoad->EndUnit();// UserDefinedLoads
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return hr;
}

HRESULT CProjectAgentImp::LiveLoadsDataProc(IStructuredSave* pSave,IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj)
{
   HRESULT hr = S_OK;
   if ( pSave )
   {
      pSave->BeginUnit(_T("LiveLoads"),6.0);

      // version 4... added fatigue live load
      // version 6... added emergency vehicle live load


      // added in version 2
      // changed to enum values in version 3
      int iaction= GetIntForLldfAction(pObj->m_Specification.RangeOfApplicabilityAction);

      pSave->put_Property(_T("IngoreLLDFRangeOfApplicability"),CComVariant(iaction));

      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("DesignLiveLoads"),pgsTypes::lltDesign);
      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("PermitLiveLoads"),pgsTypes::lltPermit);
      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("FatigueLiveLoads"),pgsTypes::lltFatigue); // added in version 4

      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("LegalRoutineLiveLoads"),pgsTypes::lltLegalRating_Routine); // added in version 5
      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("LegalSpecialLiveLoads"),pgsTypes::lltLegalRating_Special); // added in version 5
      CProjectAgentImp::SaveLiveLoad(pSave, pProgress, pObj, _T("LegalEmergencyLiveLoads"), pgsTypes::lltLegalRating_Emergency); // added in version 6
      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("PermitRoutineLiveLoads"),pgsTypes::lltPermitRating_Routine); // added in version 5
      CProjectAgentImp::SaveLiveLoad(pSave,pProgress,pObj,_T("PermitSpecialLiveLoads"),pgsTypes::lltPermitRating_Special); // added in version 5

      pSave->EndUnit(); // LiveLoads
   }
   else
   {
      // only load if the live loads are in the project. older versions have none
      if (!FAILED(pLoad->BeginUnit(_T("LiveLoads"))))
      {
         CComVariant var;
         Float64 version;
         pLoad->get_Version(&version);
         if ( 2 < version )
         {
            // changed value to enum in Version 3
            var.vt = VT_I4;
            WBFL::Tools::ReadRequired(pLoad, _T("IngoreLLDFRangeOfApplicability"),&var);
            pObj->m_Specification.RangeOfApplicabilityAction = GetLldfActionForInt(var.intVal);
            pObj->m_bGetIgnoreROAFromLibrary = false;
         }
         else if ( 2==version )
         {
            // value was bool in Version 2
            var.vt = VT_BOOL;
            WBFL::Tools::ReadRequired(pLoad, _T("IngoreLLDFRangeOfApplicability"),&var);
            pObj->m_Specification.RangeOfApplicabilityAction =(var.boolVal == VARIANT_TRUE ? WBFL::LRFD::RangeOfApplicabilityAction::Ignore : WBFL::LRFD::RangeOfApplicabilityAction::Enforce);
            pObj->m_bGetIgnoreROAFromLibrary = false;
         }
         else
         {
            pObj->m_bGetIgnoreROAFromLibrary = true;
         }

         hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("DesignLiveLoads"),pgsTypes::lltDesign);
         if ( FAILED(hr) )
         {
            return hr;
         }

         hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("PermitLiveLoads"),pgsTypes::lltPermit);
         if ( FAILED(hr) )
         {
            return hr;
         }

         if ( 4 <= version )
         {
            hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("FatigueLiveLoads"),pgsTypes::lltFatigue);
            if ( FAILED(hr) )
            {
               return hr;
            }
         }

         if ( 5 <= version )
         {
            hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("LegalRoutineLiveLoads"),pgsTypes::lltLegalRating_Routine);
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("LegalSpecialLiveLoads"),pgsTypes::lltLegalRating_Special);
            if ( FAILED(hr) )
            {
               return hr;
            }

            if (6 <= version)
            {
               hr = CProjectAgentImp::LoadLiveLoad(pLoad, pProgress, pObj, _T("LegalEmergencyLiveLoads"), pgsTypes::lltLegalRating_Emergency);
               if (FAILED(hr))
               {
                  return hr;
               }
            }

            hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("PermitRoutineLiveLoads"),pgsTypes::lltPermitRating_Routine);
            if ( FAILED(hr) )
            {
               return hr;
            }

            hr = CProjectAgentImp::LoadLiveLoad(pLoad,pProgress,pObj,_T("PermitSpecialLiveLoads"),pgsTypes::lltPermitRating_Special);
            if ( FAILED(hr) )
            {
               return hr;
            }
         }

         hr = pLoad->EndUnit(); // LiveLoads
         if ( FAILED(hr) )
         {
            return hr;
         }
      }
   }

   return hr;
}

HRESULT CProjectAgentImp::SaveLiveLoad(IStructuredSave* pSave,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj,LPCTSTR lpszUnitName,pgsTypes::LiveLoadType llType)
{
   // version 2 added m_LiveLoads.PedestrianLoadApplicationType
   pSave->BeginUnit(lpszUnitName,2.0);

   pSave->put_Property(_T("TruckImpact"),CComVariant(pObj->m_LiveLoads.TruckImpact[llType]));
   pSave->put_Property(_T("LaneImpact"), CComVariant(pObj->m_LiveLoads.LaneImpact[llType]));

   LiveLoadSelectionContainer::size_type cnt = pObj->m_LiveLoads.SelectedLiveLoads[llType].size();
   pSave->put_Property(_T("VehicleCount"), CComVariant(cnt));
   {
      pSave->BeginUnit(_T("Vehicles"),1.0);
      for (const auto& sel : pObj->m_LiveLoads.SelectedLiveLoads[llType])
      {
         const std::_tstring& name = sel.EntryName;
         pSave->put_Property(_T("VehicleName"), CComVariant(name.c_str()));
      }

      pSave->EndUnit(); // Vehicles
   }

   // m_LiveLoads.PedestrianLoadApplicationType
   // Save valid values only for non-rating llTypes
   LONG app_type = (llType<pgsTypes::lltDesign || llType>pgsTypes::lltFatigue) ? INVALID_INDEX : pObj->m_LiveLoads.PedestrianLoadApplicationType[llType];
   pSave->put_Property(_T("PedestrianLoadApplicationType"), CComVariant(app_type));


   pSave->EndUnit();

   return S_OK;
}

HRESULT CProjectAgentImp::LoadLiveLoad(IStructuredLoad* pLoad,std::shared_ptr<IEAFProgress> pProgress,CProjectAgentImp* pObj,LPCTSTR lpszUnitName,pgsTypes::LiveLoadType llType)
{
   const LiveLoadLibrary* pLiveLoadLibrary = pObj->m_pLibMgr->GetLiveLoadLibrary();

   HRESULT hr = pLoad->BeginUnit(lpszUnitName);
   if ( FAILED(hr) )
   {
      return hr;
   }

   Float64 vers;
   pLoad->get_Version(&vers);

   CComVariant var;
   var.vt = VT_R8;
   hr = pLoad->get_Property(_T("TruckImpact"),&var);
   if ( FAILED(hr) )
   {
      return hr;
   }

   pObj->m_LiveLoads.TruckImpact[llType] = var.dblVal;

   var.Clear();
   var.vt = VT_R8;
   hr = pLoad->get_Property(_T("LaneImpact"),&var);
   if ( FAILED(hr) )
   {
      return hr;
   }

   pObj->m_LiveLoads.LaneImpact[llType] = var.dblVal;

   var.Clear();
   var.vt = VT_INDEX;
   hr = WBFL::Tools::ReadCount(pLoad, _T("VehicleCount"), &var);
   if ( FAILED(hr) )
   {
      return hr;
   }

   IndexType nVehicles = VARIANT2INDEX(var);

   {
      hr = pLoad->BeginUnit(_T("Vehicles"));
      if ( FAILED(hr) )
      {
         return hr;
      }

      pObj->m_LiveLoads.SelectedLiveLoads[llType].clear();

      bool was_pedestrian=false; // pedestrian loads used to be saved as vehicles
      for (IndexType vehIndex = 0; vehIndex < nVehicles; vehIndex++)
      {
         var.Clear();
         var.vt = VT_BSTR;
         hr = pLoad->get_Property(_T("VehicleName"), &var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         _bstr_t vnam(var.bstrVal);

         if (vnam == _bstr_t(_T("Pedestrian on Sidewalk")))
         {
            ATLASSERT(vers<2.0); // should not been saving this in new versions
            was_pedestrian = true; 
         }
         else
         {
            LiveLoadSelection sel;
            sel.EntryName = vnam;
            pObj->m_LiveLoads.SelectedLiveLoads[llType].insert(sel);
         }
      }

      // assocated library entry
      LiveLoadSelectionIterator iter(pObj->m_LiveLoads.SelectedLiveLoads[llType].begin());
      LiveLoadSelectionIterator end(pObj->m_LiveLoads.SelectedLiveLoads[llType].end());
      for ( ; iter != end; iter++ )
      {
         LiveLoadSelection& sel(const_cast<LiveLoadSelection&>(*iter));
         if ( !pObj->IsReservedLiveLoad(sel.EntryName) )
         {
            use_library_entry(&pObj->m_LibObserver,
                              sel.EntryName,
                              &sel.pEntry,
                              *pLiveLoadLibrary);
         }
      }

      hr = pLoad->EndUnit(); // Vehicles
      if ( FAILED(hr) )
      {
         return hr;
      }

      // m_LiveLoads.PedestrianLoadApplicationType
      if (vers>1.0)
      {
         var.Clear();
         var.vt = VT_I4;
         hr = pLoad->get_Property(_T("PedestrianLoadApplicationType"),&var);
         if ( FAILED(hr) )
         {
            return hr;
         }

         // Save valid values only for non-rating llTypes
         if(!(llType<pgsTypes::lltDesign || llType>pgsTypes::lltFatigue))
         {
            ATLASSERT(var.lVal!=INVALID_INDEX);
            pObj->m_LiveLoads.PedestrianLoadApplicationType[llType] = (PedestrianLoadApplicationType)var.lVal;
         }
      }
      else
      {
         if(!(llType<pgsTypes::lltDesign || llType>pgsTypes::lltFatigue))
         {
            pObj->m_LiveLoads.PedestrianLoadApplicationType[llType] = was_pedestrian ? ILiveLoads::PedConcurrentWithVehicular : ILiveLoads::PedDontApply;
         }
      }
   }



   hr = pLoad->EndUnit();
   if ( FAILED(hr) )
   {
      return hr;
   }

   return S_OK;
}

#if defined _DEBUG
bool CProjectAgentImp::AssertValid() const
{
   // Check Libraries
   if (m_pLibMgr==0)
   {
      return false;
   }

   // Check pier order
   const CSpanData2* pSpan = m_BridgeDescription.GetSpan(0);
   while ( pSpan )
   {
      const CPierData2* pPrevPier = pSpan->GetPrevPier();
      const CPierData2* pNextPier = pSpan->GetNextPier();

      if ( pNextPier->GetStation() <= pPrevPier->GetStation() )
      {
         // Error... piers not sorted correctly
         WBFL_LOG(_T("PGS.ProjectAgent"), Debug, _T("Piers not sorted correctly"));
         return false;
      }

      pSpan = pNextPier->GetNextSpan();
   }

   return true;
}
#endif // _DEBUG

BEGIN_STRSTORAGEMAP(CProjectAgentImp,_T("ProjectData"),8.0)
   BEGIN_UNIT(_T("ProjectProperties"),_T("Project Properties"),1.0)
      PROPERTY(_T("BridgeName"),SDT_STDSTRING, m_Properties.BridgeName )
      PROPERTY(_T("BridgeId"),  SDT_STDSTRING, m_Properties.BridgeID )
      PROPERTY(_T("JobNumber"), SDT_STDSTRING, m_Properties.JobNumber )
      PROPERTY(_T("Engineer"),  SDT_STDSTRING, m_Properties.Engineer )
      PROPERTY(_T("Company"),   SDT_STDSTRING, m_Properties.Company )
      PROPERTY(_T("Comments"),  SDT_STDSTRING, m_Properties.Comments )
   END_UNIT // Project Properties

   BEGIN_UNIT(_T("ProjectSettings"),_T("Project Settings"),2.0)
      PROP_CALLBACK(CProjectAgentImp::UnitModeProc)
      PROP_CALLBACK(CProjectAgentImp::InputRuleSetProc) // added in version 2
      //PROPERTY(_T("Units"), SDT_I4, m_Units )
   END_UNIT // Project Settings

   BEGIN_UNIT(_T("Environment"), _T("Environmental Parameters"), 2.0)
    //PROPERTY(_T("ExpCond"), SDT_I4, m_Environment.ExposureCondition )
    //PROPERTY(_T("RelHumidity"), SDT_R8, m_Environment.RelHumidity )
    PROP_CALLBACK(CProjectAgentImp::EnvironmentProc)
   END_UNIT // Environment


   BEGIN_UNIT(_T("Alignment"),_T("Roadway Alignment"),1.0)
      PROP_CALLBACK(CProjectAgentImp::AlignmentProc)
   END_UNIT // Alignment

   BEGIN_UNIT(_T("Profile"),_T("Roadway Profile"),1.0)
      PROP_CALLBACK(CProjectAgentImp::ProfileProc)
   END_UNIT // Profile

   BEGIN_UNIT(_T("Crown"),_T("Roadway Crown"),1.0)
      PROP_CALLBACK(CProjectAgentImp::SuperelevationProc)
   END_UNIT // Crown

   PROP_CALLBACK(CProjectAgentImp::PierDataProc)
   PROP_CALLBACK(CProjectAgentImp::XSectionDataProc)
   PROP_CALLBACK(CProjectAgentImp::BridgeDescriptionProc)
   PROP_CALLBACK(CProjectAgentImp::PrestressingDataProc )
   PROP_CALLBACK(CProjectAgentImp::ShearDataProc )
   PROP_CALLBACK(CProjectAgentImp::LongitudinalRebarDataProc )
   PROP_CALLBACK(CProjectAgentImp::SpecificationProc)

   BEGIN_UNIT(_T("LoadModifiers"),_T("Load Modifiers"), 1.0 )
      PROPERTY(_T("DuctilityLevel"),   SDT_I4, m_LoadModifiers.DuctilityLevel )
      PROPERTY(_T("DuctilityFactor"),  SDT_R8, m_LoadModifiers.DuctilityFactor )
      PROPERTY(_T("ImportanceLevel"),  SDT_I4, m_LoadModifiers.ImportanceLevel )
      PROPERTY(_T("ImportanceFactor"), SDT_R8, m_LoadModifiers.ImportanceFactor )
      PROPERTY(_T("RedundancyLevel"),  SDT_I4, m_LoadModifiers.RedundancyLevel )
      PROPERTY(_T("RedundancyFactor"), SDT_R8, m_LoadModifiers.RedundancyFactor )
   END_UNIT // Load Modifiers

   PROP_CALLBACK(CProjectAgentImp::LoadFactorsProc)

   PROP_CALLBACK(CProjectAgentImp::LossesProc)

   PROP_CALLBACK(CProjectAgentImp::LiftingAndHaulingDataProc )
   PROP_CALLBACK(CProjectAgentImp::DistFactorMethodDataProc )
   PROP_CALLBACK(CProjectAgentImp::UserLoadsDataProc )
   PROP_CALLBACK(CProjectAgentImp::LiveLoadsDataProc )

   PROP_CALLBACK(CProjectAgentImp::RatingSpecificationProc)
   PROP_CALLBACK(CProjectAgentImp::EffectiveFlangeWidthProc)

END_STRSTORAGEMAP

bool CProjectAgentImp::RegisterInterfaces()
{
   EAF_AGENT_REGISTER_INTERFACES;

   REGISTER_INTERFACE(IProjectProperties);
   REGISTER_INTERFACE(IEnvironment);
   REGISTER_INTERFACE(IRoadwayData);
   REGISTER_INTERFACE(IBridgeDescription);
   REGISTER_INTERFACE(IProjectEdit);
   REGISTER_INTERFACE(ISegmentData);
   REGISTER_INTERFACE(IShear);
   REGISTER_INTERFACE(ILongitudinalRebar);
   REGISTER_INTERFACE(ISpecification);
   REGISTER_INTERFACE(IRatingSpecification);
   REGISTER_INTERFACE(ILibraryNames);
   REGISTER_INTERFACE(ILibrary);
   REGISTER_INTERFACE(ILoadModifiers);
   REGISTER_INTERFACE(ISegmentLifting);
   REGISTER_INTERFACE(ISegmentHauling);
   REGISTER_INTERFACE(IImportProjectLibrary);
   REGISTER_INTERFACE(IUserDefinedLoadData);
   REGISTER_INTERFACE(IEvents);
   REGISTER_INTERFACE(ILimits);
   REGISTER_INTERFACE(ILoadFactors);
   REGISTER_INTERFACE(ILiveLoads);
   REGISTER_INTERFACE(IEventMap);
   REGISTER_INTERFACE(IEffectiveFlangeWidth);
   REGISTER_INTERFACE(ILossParameters);
   REGISTER_INTERFACE(IValidate);

   return true;
};

bool CProjectAgentImp::Init()
{
   EAF_AGENT_INIT;

   // The document's Undo list records every edit of the project. Extension agents can join too, so their input is edited together with it
   GET_IFACE(IEAFTransactions, pTransactions);
   pTransactions->JoinEdits(m_Edits);

   return true;
}

bool CProjectAgentImp::Reset()
{
   EAF_AGENT_RESET;

   GET_IFACE(IEAFTransactions, pTransactions);
   pTransactions->LeaveEdits(m_Edits); // this empties the Undo list, which has copies of our data

   if ( m_pLibMgr )
   {
      m_pLibMgr->SetChangeHandler(nullptr); // the document has the libraries, and they are there longer than this agent
      ReleaseBridgeLibraryEntries();

      // Spec Library
      const SpecLibrary& rspeclib = *(m_pLibMgr->GetSpecLibrary());
      if (m_Specification.pEntry!=0)
      {
         release_library_entry( &m_LibObserver,
                                m_Specification.pEntry,
                                *(m_pLibMgr->GetSpecLibrary()) );
      }


      // Rating Spec Library
      release_library_entry( &m_LibObserver, 
                             m_Rating.pEntry,
                             *(m_pLibMgr->GetRatingLibrary()) );


      // Live Load Library
      const LiveLoadLibrary& pLiveLoadLibrary = *(m_pLibMgr->GetLiveLoadLibrary());
      int nLLTypes = (int)pgsTypes::lltLiveLoadTypeCount;
      for ( int i = 0; i < nLLTypes; i++ )
      {
         pgsTypes::LiveLoadType llType = (pgsTypes::LiveLoadType)i;
         LiveLoadSelectionIterator it;
         for (it = m_LiveLoads.SelectedLiveLoads[llType].begin(); it != m_LiveLoads.SelectedLiveLoads[llType].end(); it++)
         {
            if ( it->pEntry )
            {
               release_library_entry( &m_LibObserver, 
                                      it->pEntry,
                                      pLiveLoadLibrary);
            }
         }
      }
   }

   m_BridgeDescription.Clear();

   return S_OK;
}

CLSID CProjectAgentImp::GetCLSID() const
{
   return CLSID_ProjectAgent;
}

bool CProjectAgentImp::ShutDown()
{
   EAF_AGENT_SHUTDOWN;

   return true;
}

void CProjectAgentImp::UseBridgeLibraryEntries()
{
   UseGirderLibraryEntries();

   // left traffic barrier
   const TrafficBarrierLibrary& rbarlib = m_pLibMgr->GetTrafficBarrierLibrary();
   CRailingSystem* pRailingSystem = m_BridgeDescription.GetLeftRailingSystem();
   const TrafficBarrierEntry* pEntry = nullptr;

   use_library_entry( &m_LibObserver,
                      pRailingSystem->strExteriorRailing,
                      &pEntry,
                      m_pLibMgr->GetTrafficBarrierLibrary());
   pRailingSystem->SetExteriorRailing(pEntry);

   if ( pRailingSystem->bUseInteriorRailing )
   {
      use_library_entry( &m_LibObserver,
                         pRailingSystem->strInteriorRailing,
                         &pEntry,
                        m_pLibMgr->GetTrafficBarrierLibrary());
      
      pRailingSystem->SetInteriorRailing(pEntry);
   }

   // right traffic barrier
   pRailingSystem = m_BridgeDescription.GetRightRailingSystem();

   use_library_entry( &m_LibObserver,
                      pRailingSystem->strExteriorRailing,
                      &pEntry,
                      m_pLibMgr->GetTrafficBarrierLibrary());
   
   pRailingSystem->SetExteriorRailing(pEntry);

   if ( pRailingSystem->bUseInteriorRailing )
   {
      use_library_entry( &m_LibObserver,
                         pRailingSystem->strInteriorRailing,
                         &pEntry,
                         m_pLibMgr->GetTrafficBarrierLibrary());

      pRailingSystem->SetInteriorRailing(pEntry);
   }
}

void CProjectAgentImp::UseSegmentLibraryEntries(CPrecastSegmentData* pSegment)
{
   const HaulTruckLibrary* pHaulTruckLibrary = m_pLibMgr->GetHaulTruckLibrary();
   const HaulTruckLibraryEntry* pHaulTruckEntry;
   use_library_entry(&m_LibObserver, pSegment->HandlingData.HaulTruckName, &pHaulTruckEntry, *pHaulTruckLibrary);
   pSegment->HandlingData.pHaulTruckLibraryEntry = pHaulTruckEntry;

   UseDuctLibraryEntries(pSegment);
}

void CProjectAgentImp::ReleaseSegmentLibraryEntries(CPrecastSegmentData* pSegment)
{
   const HaulTruckLibrary* pHaulTruckLibrary = m_pLibMgr->GetHaulTruckLibrary();
   release_library_entry(&m_LibObserver, pSegment->HandlingData.pHaulTruckLibraryEntry, *pHaulTruckLibrary);

   ReleaseDuctLibraryEntries(pSegment);
}

void CProjectAgentImp::FixUpGirderFamilyName()
{
   // The girder family name is stored in the project file. If a beam factory changes the
   // family it belongs to, the stored name no longer matches the girders in the bridge and
   // the girder can't be selected in the Bridge Description dialog.
   //
   // Known case: The "Double Tee (WSDOT)" beam (MultiWeb2Factory) used to report the
   // "Ribbed Girder" family. It now reports the "Double Tee" family.
   //
   // If every girder in the bridge belongs to the same family, and that isn't the family
   // stored in the file, use the girders' family. If the girders belong to different families
   // (e.g., a project mixing "Ribbed Girder" and "Double Tee (WSDOT)" girders saved when both
   // reported the "Ribbed Girder" family) there isn't a single correct family so nothing is changed.
   std::_tstring strFamilyName;
   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
   {
      const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
      {
         const GirderLibraryEntry* pGirderEntry = pGroup->GetGirder(gdrIdx)->GetGirderLibraryEntry();
         if (pGirderEntry == nullptr)
         {
            return; // can't determine the family
         }

         std::_tstring strGirderFamilyName = pGirderEntry->GetGirderFamilyName();
         if (strFamilyName.empty())
         {
            strFamilyName = strGirderFamilyName;
         }
         else if (strFamilyName != strGirderFamilyName)
         {
            return; // girders are from more than one family
         }
      }
   }

   if (!strFamilyName.empty() && strFamilyName != std::_tstring(m_BridgeDescription.GetGirderFamilyName()))
   {
      m_BridgeDescription.SetGirderFamilyName(strFamilyName.c_str());
   }
}

void CProjectAgentImp::UseGirderLibraryEntries()
{
   UseDuctLibraryEntries();

   if ( m_pLibMgr )
   {
      // Girders
      const GirderLibrary&  girderLibrary = m_pLibMgr->GetGirderLibrary();
      const GirderLibraryEntry* pGirderEntry = nullptr;

      use_library_entry( &m_LibObserver,
                         m_BridgeDescription.GetGirderName(), 
                         &pGirderEntry, 
                         girderLibrary);
      m_BridgeDescription.SetGirderLibraryEntry(pGirderEntry);

#if defined _DEBUG
      if ( pGirderEntry )
      {
         ATLASSERT(m_BridgeDescription.GetGirderName() == m_BridgeDescription.GetGirderLibraryEntry()->GetName());
      }
#endif

      const HaulTruckLibrary* pHaulTruckLibrary = m_pLibMgr->GetHaulTruckLibrary();
      const HaulTruckLibraryEntry* pHaulTruckEntry;

      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GroupIndexType nGirderTypeGroups = pGroup->GetGirderTypeGroupCount();
         for ( GroupIndexType girderTypeGroupIdx = 0; girderTypeGroupIdx < nGirderTypeGroups; girderTypeGroupIdx++ )
         {
            GirderIndexType firstGdrIdx, lastGdrIdx;
            std::_tstring strGirderName;
            pGroup->GetGirderTypeGroup(girderTypeGroupIdx,&firstGdrIdx,&lastGdrIdx,&strGirderName);

            for ( GirderIndexType gdrIdx = firstGdrIdx; gdrIdx <= lastGdrIdx; gdrIdx++ )
            {
               use_library_entry(&m_LibObserver,
                                 strGirderName,
                                 &pGirderEntry,
                                 girderLibrary);

               CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
               pGirder->SetGirderLibraryEntry(pGirderEntry);

               SegmentIndexType nSegments = pGirder->GetSegmentCount();
               for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
               {
                  CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
                  if ( pSegment->Strands.GetStrandMaterial(pgsTypes::Straight) == nullptr )
                  {
                     pSegment->Strands.SetStrandMaterial(pgsTypes::Straight,WBFL::LRFD::StrandPool::GetInstance()->FindStrand(
                        WBFL::Materials::PsStrand::Grade::Gr1725,
                        WBFL::Materials::PsStrand::Type::StressRelieved,
                        WBFL::Materials::PsStrand::Coating::None,
                        WBFL::Materials::PsStrand::Size::D635));
                  }

                  if ( pSegment->Strands.GetStrandMaterial(pgsTypes::Harped) == nullptr )
                  {
                     pSegment->Strands.SetStrandMaterial(pgsTypes::Harped,WBFL::LRFD::StrandPool::GetInstance()->FindStrand(
                        WBFL::Materials::PsStrand::Grade::Gr1725,
                        WBFL::Materials::PsStrand::Type::StressRelieved,
                        WBFL::Materials::PsStrand::Coating::None,
                        WBFL::Materials::PsStrand::Size::D635));
                  }

                  if ( pSegment->Strands.GetStrandMaterial(pgsTypes::Temporary)== nullptr )
                  {
                     pSegment->Strands.SetStrandMaterial(pgsTypes::Temporary,WBFL::LRFD::StrandPool::GetInstance()->FindStrand(
                        WBFL::Materials::PsStrand::Grade::Gr1725,
                        WBFL::Materials::PsStrand::Type::StressRelieved,
                        WBFL::Materials::PsStrand::Coating::None,
                        WBFL::Materials::PsStrand::Size::D635));
                  }

                  use_library_entry(&m_LibObserver,pSegment->HandlingData.HaulTruckName,&pHaulTruckEntry,*pHaulTruckLibrary);
                  pSegment->HandlingData.pHaulTruckLibraryEntry = pHaulTruckEntry;
               }// segment loop
            }// girder loop
         }// girder type loop
      }// group loop
   }
}

void CProjectAgentImp::UseDuctLibraryEntries()
{
   if ( m_pLibMgr )
   {
      // Ducts
      const DuctLibrary* pDuctLibrary = m_pLibMgr->GetDuctLibrary();
      const DuctLibraryEntry* pEntry;

      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

            // Field installed tendons
            CPTData* pPTData = pGirder->GetPostTensioning();
            DuctIndexType nDucts = pPTData->GetDuctCount();
            for ( DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++ )
            {
               CDuctData* pDuct = pPTData->GetDuct(ductIdx);
               use_library_entry(&m_LibObserver,
                                 pDuct->Name,
                                 &pEntry,
                                 *pDuctLibrary);
               pDuct->pDuctLibEntry = pEntry;
            } // duct loop

            // plant installed tendons
            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               UseDuctLibraryEntries(pSegment);
            } // segment loop
         }// girder loop
      }// group loop
   }
}

void CProjectAgentImp::UseDuctLibraryEntries(CPrecastSegmentData* pSegment)
{
   if (m_pLibMgr)
   {
      // Ducts
      const DuctLibrary* pDuctLibrary = m_pLibMgr->GetDuctLibrary();
      const DuctLibraryEntry* pEntry;

      DuctIndexType nDucts = pSegment->Tendons.GetDuctCount();
      for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
      {
         CSegmentDuctData* pDuct = pSegment->Tendons.GetDuct(ductIdx);
         use_library_entry(&m_LibObserver, pDuct->Name, &pEntry, *pDuctLibrary);
         pDuct->pDuctLibEntry = pEntry;
      } // duct loop
   }
}

void CProjectAgentImp::ReleaseBridgeLibraryEntries()
{
   if ( m_pLibMgr )
   {
      ReleaseGirderLibraryEntries();

      // traffic barrier
      const TrafficBarrierLibrary& rbarlib = m_pLibMgr->GetTrafficBarrierLibrary();

      if ( m_BridgeDescription.GetLeftRailingSystem()->GetExteriorRailing() )
      {
         release_library_entry( &m_LibObserver,
                                m_BridgeDescription.GetLeftRailingSystem()->GetExteriorRailing(),
                                m_pLibMgr->GetTrafficBarrierLibrary());
         m_BridgeDescription.GetLeftRailingSystem()->SetExteriorRailing(nullptr);
      }

      if ( m_BridgeDescription.GetLeftRailingSystem()->GetInteriorRailing() )
      {
         release_library_entry( &m_LibObserver,
                                m_BridgeDescription.GetLeftRailingSystem()->GetInteriorRailing(),
                                m_pLibMgr->GetTrafficBarrierLibrary());
         m_BridgeDescription.GetLeftRailingSystem()->SetInteriorRailing(nullptr);
      }


      if ( m_BridgeDescription.GetRightRailingSystem()->GetExteriorRailing() )
      {
         release_library_entry( &m_LibObserver,
                                m_BridgeDescription.GetRightRailingSystem()->GetExteriorRailing(),
                                m_pLibMgr->GetTrafficBarrierLibrary());
         m_BridgeDescription.GetRightRailingSystem()->SetExteriorRailing(nullptr);
      }

      if ( m_BridgeDescription.GetRightRailingSystem()->GetInteriorRailing() )
      {
         release_library_entry( &m_LibObserver,
                                m_BridgeDescription.GetRightRailingSystem()->GetInteriorRailing(),
                                m_pLibMgr->GetTrafficBarrierLibrary());
         m_BridgeDescription.GetRightRailingSystem()->SetInteriorRailing(nullptr);
      }
   }
}

void CProjectAgentImp::ReleaseGirderLibraryEntries()
{
   if ( m_pLibMgr )
   {
      ReleaseDuctLibraryEntries();

      // girder entry
      const GirderLibrary& girderLibrary = m_pLibMgr->GetGirderLibrary();
      if (m_BridgeDescription.GetGirderLibraryEntry() != nullptr)
      {
         release_library_entry( &m_LibObserver,
                                m_BridgeDescription.GetGirderLibraryEntry(), 
                                girderLibrary);
      
      }

      const HaulTruckLibrary* pHaulTruckLibrary = m_pLibMgr->GetHaulTruckLibrary();

      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            release_library_entry(&m_LibObserver,pGirder->GetGirderLibraryEntry(),girderLibrary);
            pGirder->SetGirderLibraryEntry(nullptr);

            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               release_library_entry(&m_LibObserver,pSegment->HandlingData.pHaulTruckLibraryEntry,*pHaulTruckLibrary);
               pSegment->HandlingData.pHaulTruckLibraryEntry = nullptr;
            }
         }
      }

      // this must be done dead last because the Girder could be referencing the
      // bridge's girder library entry
      m_BridgeDescription.SetGirderLibraryEntry(nullptr);
   }
}

void CProjectAgentImp::ReleaseDuctLibraryEntries()
{
   if ( m_pLibMgr )
   {
      // duct entry
      const DuctLibrary* pDuctLibrary = m_pLibMgr->GetDuctLibrary();

      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

            // field installed tendons
            CPTData* pPTData = pGirder->GetPostTensioning();
            DuctIndexType nDucts = pPTData->GetDuctCount();
            for ( DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++ )
            {
               CDuctData* pDuctData = pPTData->GetDuct(ductIdx);
               release_library_entry(&m_LibObserver,pDuctData->pDuctLibEntry,*pDuctLibrary);
               pDuctData->pDuctLibEntry = nullptr;
            }

            // plant installed tendons
            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               ReleaseDuctLibraryEntries(pSegment);
            }
         }
      }
   }
}

void CProjectAgentImp::ReleaseDuctLibraryEntries(CPrecastSegmentData* pSegment)
{
   if (m_pLibMgr)
   {
      // duct entry
      const DuctLibrary* pDuctLibrary = m_pLibMgr->GetDuctLibrary();

      DuctIndexType nDucts = pSegment->Tendons.GetDuctCount();
      for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
      {
         CSegmentDuctData* pDuctData = pSegment->Tendons.GetDuct(ductIdx);
         release_library_entry(&m_LibObserver, pDuctData->pDuctLibEntry, *pDuctLibrary);
         pDuctData->pDuctLibEntry = nullptr;
      }
   }
}

void CProjectAgentImp::UpdateConcreteMaterial()
{
   bool bAfter2015 = (WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2016Interims <= WBFL::LRFD::BDSManager::GetEdition() ? true : false);
   // starting with LRFD 2016, AllLightweight is not a valid concrete type. Concrete is either Normal weight or lightweight.
   // We are using SandLightweight to mean lightweight so updated the concrete type if needed.

   // Also, LRFD changed the equation for modulus of elasticity. If Mod E is computed, recompute the value

   // K1 and K2 are part of the LRFD equation, so they are applied to a computed modulus but not to a modulus given by the user.
   // GetEcCorrectionFactor is 1.0 before the 2005 interims.
   const auto update_modulus = [](CConcreteMaterial& concrete)
   {
      const auto type = (WBFL::Materials::ConcreteType)concrete.Type;
      const Float64 K = WBFL::LRFD::ConcreteUtil::GetEcCorrectionFactor(concrete.EcK1, concrete.EcK2);
      if (!concrete.bUserEci) concrete.Eci = K * WBFL::LRFD::ConcreteUtil::ModE(type, concrete.Fci, concrete.StrengthDensity, false);
      if (!concrete.bUserEc)  concrete.Ec  = K * WBFL::LRFD::ConcreteUtil::ModE(type, concrete.Fc,  concrete.StrengthDensity, false);
   };

   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
            update_modulus(pSegment->Material.Concrete);

            if ( bAfter2015 && pSegment->Material.Concrete.Type == pgsTypes::AllLightweight )
            {
               pSegment->Material.Concrete.Type = pgsTypes::SandLightweight;
            }

            CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
            if ( pClosureJoint )
            {
               update_modulus(pClosureJoint->GetConcrete());

               if ( bAfter2015 && pClosureJoint->GetConcrete().Type == pgsTypes::AllLightweight )
               {
                  pClosureJoint->GetConcrete().Type = pgsTypes::SandLightweight;
               }
            }
         }
      }
   }

   CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();
   if ( pDeck )
   {
      update_modulus(pDeck->Concrete);

      if ( bAfter2015 && pDeck->Concrete.Type == pgsTypes::AllLightweight )
      {
         pDeck->Concrete.Type = pgsTypes::SandLightweight;
      }
   }
}

void CProjectAgentImp::UpdateTimeDependentMaterials()
{
   // The spec was changed from one that did not use time-step analysis to
   // one that does. We want to keep the concrete parameters the same so
   // update them here
   // There aren't any closure joints. We can't go from a non-time step method to a time-step method unless we have a regular precast girder bridge.
   CStrengthCurveFitter(m_BridgeDescription, m_Specification.pEntry->GetPrestressLossCriteria().TimeDependentConcreteModel).Fit();

   // There isn't an f'ci for the deck so we can't curve fit the time-dependent model
   // Do nothing and use the default values...
   //CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();
   //if ( pDeck )
   //{
   //   EventIndexType eventIdx = m_BridgeDescription.GetTimelineManager()->GetCastDeckEventIndex();
   //   const CTimelineEvent* pEvent = m_BridgeDescription.GetTimelineManager()->GetEventByIndex(eventIdx);
   //   Float64 ti = pEvent->GetCastDeckActivity().GetTotalCuringDuration();

   //   pDeck->Concrete.bBasePropertiesOnInitialValues = false;

   //   pDeck->Concrete.bACIUserParameters = true;
   //   WBFL::Materials::ACI209Concrete::ComputeParameters(pDeck->Concrete.Fci,ti,pDeck->Concrete.Fc,28.0,&pDeck->Concrete.A,&pDeck->Concrete.B);
   //   pDeck->Concrete.A = WBFL::Units::ConvertToSysUnits(pDeck->Concrete.A,WBFL::Units::Measure::Day);

   //   pDeck->Concrete.bCEBFIPUserParameters = true;
   //   WBFL::Materials::CEBFIPConcrete::ComputeParameters(pDeck->Concrete.Fci,ti,pDeck->Concrete.Fc,28.0,&pDeck->Concrete.S);
   //}
}

void CProjectAgentImp::UpdateStrandMaterial()
{
   // Get the lookup key for the strand material based on the current units
   const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();

   std::map<CSegmentKey,Int64> strandKeys[3]; // map value is strand pool key, array index is strand type
   std::map<CSegmentKey, Int64> segmentTendonKeys;
   std::map<CGirderKey,Int64> tendonKeys; // map value of strand pool key for ducts

   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         CGirderKey girderKey(pGirder->GetGirderKey());

         CPTData* pPTData = pGirder->GetPostTensioning();
         Int64 strand_pool_key = pPool->GetStrandKey(pPTData->pStrand);
         tendonKeys.insert(std::make_pair(girderKey,strand_pool_key));

         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);

            CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);
            for ( int i = 0; i < 3; i++ )
            {
               pgsTypes::StrandType type = (pgsTypes::StrandType)i;
               const auto* pStrandMaterial = pSegment->Strands.GetStrandMaterial(type);
               strand_pool_key = pPool->GetStrandKey(pStrandMaterial);
               strandKeys[type].insert(std::make_pair(segmentKey,strand_pool_key));
            }

            strand_pool_key = pPool->GetStrandKey(pSegment->Tendons.m_pStrand);
            segmentTendonKeys.insert(std::make_pair(segmentKey, strand_pool_key));
         }
      }
   }

   // change the units
   WBFL::LRFD::BDSManager::SetEdition( m_Specification.pEntry->GetSpecificationCriteria().GetEdition() );
   WBFL::LRFD::BDSManager::SetUnits( m_Specification.pEntry->GetSpecificationCriteria().Units );

   // Get the new strand material based on the new units
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         CGirderKey girderKey(pGirder->GetGirderKey());

         Int64 strand_pool_key = tendonKeys[girderKey];
         CPTData* pPTData = pGirder->GetPostTensioning();
         pPTData->pStrand = pPool->FindStrand(strand_pool_key);

         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);

            CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);
            for ( int i = 0; i < 3; i++ )
            {
               strand_pool_key = strandKeys[i][segmentKey];
               pSegment->Strands.SetStrandMaterial((pgsTypes::StrandType)i,pPool->FindStrand(strand_pool_key));
            }

            strand_pool_key = segmentTendonKeys[segmentKey];
            pSegment->Tendons.m_pStrand = pPool->FindStrand(strand_pool_key);
         }
      }
   }

   m_bUpdateJackingForce = true;
}

void CProjectAgentImp::VerifyRebarGrade()
{
   GET_IFACE_NOCHECK(IEAFStatusCenter,pStatusCenter);

   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);

            if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEdition2004 && (pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade75 || pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade80 || pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade100 || pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade120))
            {
               pSegment->LongitudinalRebarData.BarType = WBFL::Materials::Rebar::Type::A615;
               pSegment->LongitudinalRebarData.BarGrade = WBFL::Materials::Rebar::Grade::Grade60;

               CString strMsg;
               strMsg.Format(_T("Grade 75, greater, reinforcement can only be used with %s, %s or later.\nLongitudinal reinforcement for Group %d Girder %s Segment %d has been changed to %s"),
                  WBFL::LRFD::BDSManager::GetSpecificationName(),
                  WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::ThirdEdition2004),
                  LABEL_GROUP(grpIdx), LABEL_GIRDER(gdrIdx), LABEL_SEGMENT(segIdx),
                  WBFL::LRFD::RebarPool::GetMaterialName(pSegment->LongitudinalRebarData.BarType, pSegment->LongitudinalRebarData.BarGrade).c_str());

               pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Longitudinal"), strMsg, PGS::MakeGirderLocation(pSegment->GetSegmentKey(), GIRDERDLG_PAGE_LONGREBAR)));
            }
            else if (WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims && (pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade100 || pSegment->LongitudinalRebarData.BarGrade == WBFL::Materials::Rebar::Grade120))
            {
               pSegment->LongitudinalRebarData.BarType = WBFL::Materials::Rebar::Type::A615;
               pSegment->LongitudinalRebarData.BarGrade = WBFL::Materials::Rebar::Grade::Grade60;

               CString strMsg;
               strMsg.Format(_T("Grade 100 reinforcement can only be used with %s, %s or later.\nLongitudinal reinforcement for Group %d Girder %s Segment %d has been changed to %s"),
                              WBFL::LRFD::BDSManager::GetSpecificationName(),
                              WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims),
                              LABEL_GROUP(grpIdx),LABEL_GIRDER(gdrIdx),LABEL_SEGMENT(segIdx),
                              WBFL::LRFD::RebarPool::GetMaterialName(pSegment->LongitudinalRebarData.BarType, pSegment->LongitudinalRebarData.BarGrade).c_str());

               pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Longitudinal"), strMsg, PGS::MakeGirderLocation(pSegment->GetSegmentKey(), GIRDERDLG_PAGE_LONGREBAR)));
            }

            if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEdition2004 && (pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade75 || pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade80 || pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade100 || pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade120))
            {
               pSegment->ShearData.ShearBarType = WBFL::Materials::Rebar::Type::A615;
               pSegment->ShearData.ShearBarGrade = WBFL::Materials::Rebar::Grade::Grade60;

               CString strMsg;
               strMsg.Format(_T("Grade 75, greater, reinforcement can only be used with %s, %s or later.\nTransverse reinforcement for Group %d Girder %s Segment %d has been changed to %s"),
                  WBFL::LRFD::BDSManager::GetSpecificationName(),
                  WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::ThirdEdition2004),
                  LABEL_GROUP(grpIdx), LABEL_GIRDER(gdrIdx), LABEL_SEGMENT(segIdx),
                  WBFL::LRFD::RebarPool::GetMaterialName(pSegment->ShearData.ShearBarType, pSegment->ShearData.ShearBarGrade).c_str());

               pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Transverse"), strMsg, PGS::MakeGirderLocation(pSegment->GetSegmentKey(), GIRDERDLG_PAGE_SHEAR)));
            }
            else if ( WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims && (pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade100 || pSegment->ShearData.ShearBarGrade == WBFL::Materials::Rebar::Grade120))
            {
               pSegment->ShearData.ShearBarType = WBFL::Materials::Rebar::Type::A615;
               pSegment->ShearData.ShearBarGrade = WBFL::Materials::Rebar::Grade::Grade60;

               CString strMsg;
               strMsg.Format(_T("Grade 100, greater, reinforcement can only be used with %s, %s or later.\nTransverse reinforcement for Group %d Girder %s Segment %d has been changed to %s"),
                              WBFL::LRFD::BDSManager::GetSpecificationName(),
                              WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims),
                              LABEL_GROUP(grpIdx),LABEL_GIRDER(gdrIdx),LABEL_SEGMENT(segIdx),
                              WBFL::LRFD::RebarPool::GetMaterialName(pSegment->ShearData.ShearBarType, pSegment->ShearData.ShearBarGrade).c_str());

               pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Transverse"), strMsg, PGS::MakeGirderLocation(pSegment->GetSegmentKey(), GIRDERDLG_PAGE_SHEAR)));
            }

            CClosureJointData* pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);
            if ( pClosure )
            {
               if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEdition2004 && (pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade75 || pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade80 || pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade100 || pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade120))
               {
                  pClosure->GetRebar().BarType = WBFL::Materials::Rebar::Type::A615;
                  pClosure->GetRebar().BarGrade = WBFL::Materials::Rebar::Grade::Grade60;

                  CString strMsg;
                  strMsg.Format(_T("Grade 75, or greater, reinforcement can only be used with %s, %s or later.\nLongitudinal reinforcement for Group %d Girder %s Closure Joint %d has been changed to %s"),
                     WBFL::LRFD::BDSManager::GetSpecificationName(),
                     WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::ThirdEdition2004),
                     LABEL_GROUP(grpIdx), LABEL_GIRDER(gdrIdx), LABEL_SEGMENT(segIdx),
                     WBFL::LRFD::RebarPool::GetMaterialName(pClosure->GetRebar().BarType, pClosure->GetRebar().BarGrade).c_str());
                  pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Longitudinal"), strMsg, PGS::MakeClosureJointLocation(pClosure->GetClosureKey(), CLOSUREJOINTDLG_PAGE_LONGITUDINAL)));
               }
               else if ( WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims && (pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade100 || pClosure->GetRebar().BarGrade == WBFL::Materials::Rebar::Grade120))
               {
                  pClosure->GetRebar().BarType = WBFL::Materials::Rebar::Type::A615;
                  pClosure->GetRebar().BarGrade = WBFL::Materials::Rebar::Grade::Grade60;

                  CString strMsg;
                  strMsg.Format(_T("Grade 100, or greater, reinforcement can only be used with %s, %s or later.\nLongitudinal reinforcement for Group %d Girder %s Closure Joint %d has been changed to %s"),
                                 WBFL::LRFD::BDSManager::GetSpecificationName(),
                                 WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims),
                                 LABEL_GROUP(grpIdx),LABEL_GIRDER(gdrIdx),LABEL_SEGMENT(segIdx),
                                 WBFL::LRFD::RebarPool::GetMaterialName(pClosure->GetRebar().BarType, pClosure->GetRebar().BarGrade).c_str());

                  pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Longitudinal"), strMsg, PGS::MakeClosureJointLocation(pClosure->GetClosureKey(), CLOSUREJOINTDLG_PAGE_LONGITUDINAL)));
               }

               if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEdition2004 && (pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade75 || pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade80 || pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade100 || pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade120))
               {
                  pClosure->GetStirrups().ShearBarType = WBFL::Materials::Rebar::Type::A615;
                  pClosure->GetStirrups().ShearBarGrade = WBFL::Materials::Rebar::Grade::Grade60;

                  CString strMsg;
                  strMsg.Format(_T("Grade 75, or greater, reinforcement can only be used with %s, %s or later.\nTransverse reinforcement for Group %d Girder %s Closure Joint %d has been changed to %s"),
                     WBFL::LRFD::BDSManager::GetSpecificationName(),
                     WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::ThirdEdition2004),
                     LABEL_GROUP(grpIdx), LABEL_GIRDER(gdrIdx), LABEL_SEGMENT(segIdx),
                     WBFL::LRFD::RebarPool::GetMaterialName(pClosure->GetStirrups().ShearBarType, pClosure->GetStirrups().ShearBarGrade).c_str());
                  pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Transverse"), strMsg, PGS::MakeClosureJointLocation(pClosure->GetClosureKey(), CLOSUREJOINTDLG_PAGE_STIRRUPS)));
               }
               else if ( WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims && (pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade100 || pClosure->GetStirrups().ShearBarGrade == WBFL::Materials::Rebar::Grade120))
               {
                  pClosure->GetStirrups().ShearBarType = WBFL::Materials::Rebar::Type::A615;
                  pClosure->GetStirrups().ShearBarGrade = WBFL::Materials::Rebar::Grade::Grade60;

                  CString strMsg;
                  strMsg.Format(_T("Grade 100, or greater, reinforcement can only be used with %s, %s or later.\nTransverse reinforcement for Group %d Girder %s Closure Joint %d has been changed to %s"),
                                 WBFL::LRFD::BDSManager::GetSpecificationName(),
                                 WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims),
                                 LABEL_GROUP(grpIdx),LABEL_GIRDER(gdrIdx),LABEL_SEGMENT(segIdx),
                                 WBFL::LRFD::RebarPool::GetMaterialName(pClosure->GetStirrups().ShearBarType, pClosure->GetStirrups().ShearBarGrade).c_str());
                  pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Transverse"), strMsg, PGS::MakeClosureJointLocation(pClosure->GetClosureKey(), CLOSUREJOINTDLG_PAGE_STIRRUPS)));
               }
            }
         } // next segment
      } // next girder
   } // next group

   CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();
   if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEdition2004 && (pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade75 || pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade80 || pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade100 || pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade120))
   {
      pDeck->DeckRebarData.TopRebarType = WBFL::Materials::Rebar::Type::A615;
      pDeck->DeckRebarData.TopRebarGrade = WBFL::Materials::Rebar::Grade::Grade60;
      pDeck->DeckRebarData.BottomRebarType = pDeck->DeckRebarData.TopRebarType;
      pDeck->DeckRebarData.BottomRebarGrade = pDeck->DeckRebarData.TopRebarGrade;

      CString strMsg;
      strMsg.Format(_T("Grade 75, or greater, reinforcement can only be used with %s, %s or later.\nDeck reinforcement has been changed to %s"),
         WBFL::LRFD::BDSManager::GetSpecificationName(),
         WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::ThirdEdition2004, false),
         WBFL::LRFD::RebarPool::GetMaterialName(pDeck->DeckRebarData.TopRebarType, pDeck->DeckRebarData.TopRebarGrade).c_str());

      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Deck"), strMsg, PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_DECKREBAR)));
   }
   else if ( WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims && (pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade100 || pDeck->DeckRebarData.TopRebarGrade == WBFL::Materials::Rebar::Grade120))
   {
      pDeck->DeckRebarData.TopRebarType = WBFL::Materials::Rebar::Type::A615;
      pDeck->DeckRebarData.TopRebarGrade = WBFL::Materials::Rebar::Grade::Grade60;
      pDeck->DeckRebarData.BottomRebarType = pDeck->DeckRebarData.TopRebarType;
      pDeck->DeckRebarData.BottomRebarGrade = pDeck->DeckRebarData.TopRebarGrade;

      CString strMsg;
      strMsg.Format(_T("Grade 100, or greater, reinforcement can only be used with %s, %s or later.\nDeck reinforcement has been changed to %s"),
                     WBFL::LRFD::BDSManager::GetSpecificationName(),
                     WBFL::LRFD::BDSManager::GetEditionAsString(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims,false),
                     WBFL::LRFD::RebarPool::GetMaterialName(pDeck->DeckRebarData.TopRebarType, pDeck->DeckRebarData.TopRebarGrade).c_str());

      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Rebar.Deck"), strMsg, PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_DECKREBAR)));
   }
}

void CProjectAgentImp::ValidateBridgeModel()
{
   // Gets called from Fire_BridgeChanged so that every time the bridge gets changed we check the valid status

   GET_IFACE_NOCHECK(IEAFStatusCenter,pStatusCenter);

   if ( m_BridgeStabilityStatusItemID != INVALID_ID )
   {
      pStatusCenter->RemoveByID(m_BridgeStabilityStatusItemID);
      m_BridgeStabilityStatusItemID = INVALID_ID;
   }

   if ( !m_BridgeDescription.IsStable() )
   {
      m_BridgeStabilityStatusItemID = pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Error, _T("PGS.Bridge.Unstable"), _T("Bridge model is unstable. Modify the boundary conditions."), PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_FRAMING)));
   }

}

WBFL::EAF::Broker::LoadResult CProjectAgentImp::Load(WBFL::System::IStructuredLoad* pNativeStrLoad)
{
   // The internal load pipeline below (library manager merge, psgLib data-model Load calls) is
   // still COM-typed, so use the WBFLTools persistence shim until that object graph is migrated too.
   CComPtr<::IStructuredLoad> pStrLoad = WBFL::Tools::WrapAsCom(pNativeStrLoad);

   HRESULT hr = S_OK;

   m_bUpdateUserDefinedLoads = false; // assume we are loading a newer file and user defined loads don't need tweaking

//   GET_IFACE( IEAFProgress, pProgress );
//   WBFL::EAF::AutoProgress ap(pProgress);
   std::shared_ptr<IEAFProgress> pProgress = 0; // progress window causes big trouble running in windowless mode

   // Load the library data first into a temporary library. Then deal with entry
   // conflict resolution.
   // This library manager contains data that has been removed from some library entries
   WBFL::EAF::UnitMode unitMode;
   psgLibraryManager temp_manager;
   pgslibLoadLibrary(pStrLoad, &temp_manager, &unitMode, false/*not loading master library*/);

   // merge project library into master library and deal with conflicts
   GET_IFACE(IUpdateTemplates,pUpdateTemplates);
   bool bForceUpdate = pUpdateTemplates->UpdatingTemplates();

   GET_IFACE(IEAFNotification, pNotification);
   auto& notifications = pNotification->GetNotificationService();

   ConflictList the_conflict_list;
   if (!psglibDealWithLibraryConflicts(&the_conflict_list, m_pLibMgr, temp_manager, false, bForceUpdate, notifications))
   {
      return WBFL::EAF::Broker::LoadResult::Error;
   }


   const bool bLibraryEntriesReplaced = the_conflict_list.AreEntriesReplaced();
   if (the_conflict_list.AreThereAnyConflicts() && !bForceUpdate && psglibGetLibraryConflictChoice(notifications) != LibraryConflictChoice::Ask)
   {
      // The user wasn't asked, so tell what happened
      const auto message = _T("These library entries are different in the project and in the master library:\n") + the_conflict_list.GetDescription();
      GET_IFACE(IEAFStatusCenter, pStatusCenter);
      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Library.Conflicts"), message.c_str()));
   }

   // load project data - library conflicts not resolved yet (see call to ResolveLibraryConflicts below)
   STRSTG_LOAD( hr, pStrLoad, pProgress );
   WBFL::Tools::ThrowIfLoadFailed(hr); // the document tells the user the reason, such as a file of a newer version

   IndexType curveIdx = 0;
   for (auto& curve : m_AlignmentData2.CompoundCurves)
   {
      if (curve.Radius < MIN_CURVE_RADIUS && curve.Radius != 0.0)
      {
         curve.Radius = 0;

         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         CString strMsg;
         strMsg.Format(_T("Horizontal curve %d: The curve radius is less than the minimum so it has been set to 0 to model an angle point in the alignment."), LABEL_INDEX(curveIdx));

         pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Alignment.HorizontalCurveRadius"), strMsg, PGS::MakeLocation(PGS::InputPart::Alignment, ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT)));
      }
      curveIdx++;
   }

   // there were a couple of settings moved from the spec library entry into the main program
   // if the values for this project are still in the library entry, get them now
   const SpecLibrary* pTempSpecLib = temp_manager.GetSpecLibrary();
   const SpecLibraryEntry* pTempSpecEntry = WBFL::Tools::RequireFound(pTempSpecLib->LookupEntry( m_Specification.Name.c_str() ), m_Specification.Name.c_str()); // The project can't be used without its criteria
   const auto& refactored_spec_library_parameters = pTempSpecEntry->GetRefactoredParameters();
   if (refactored_spec_library_parameters.HasAnalysisType() )
   {
      ATLASSERT(m_bGetAnalysisTypeFromLibrary);
      m_Specification.AnalysisType = refactored_spec_library_parameters.GetAnalysisType();
   }

   if (refactored_spec_library_parameters.HasLLDFRangeOfApplicabilityAction() )
   {
      ATLASSERT(m_bGetIgnoreROAFromLibrary);
      m_Specification.RangeOfApplicabilityAction = refactored_spec_library_parameters.GetRangeOfApplicabilityAction();
   }

   // release our lock on the library entry - however this will not delete it so
   // refactored_spec_library_parameters is still in scope
   pTempSpecEntry->Release();
   pTempSpecEntry = nullptr;

   // resolve library name conflicts and update references
   if (!ResolveLibraryConflicts(the_conflict_list))
   {
      return WBFL::EAF::Broker::LoadResult::Error;
   }

   // check to see if the bridge girder spacing type is correct
   // because of changes in the way girder spacing is modeled, the girder spacing
   // type can take on invalid values... some girders now use the top width and joint spacing
   // spacing type rather than the adjacent girder spacing type.
   // this seems to be the best place to convert the spacing
   //

   // A bridge can't be modeled without the dimensions of its girders. The program saves the library entries with the project,
   // so this happens only if the file was changed or damaged outside of the program.
   for (GroupIndexType grpIdx = 0; grpIdx < m_BridgeDescription.GetGirderGroupCount(); grpIdx++)
   {
      const CGirderGroupData* pGirderGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGirderGroup->GetGirderCount(); gdrIdx++)
      {
         const CSplicedGirderData* pThisGirder = pGirderGroup->GetGirder(gdrIdx);
         WBFL::Tools::RequireFound(pThisGirder->GetGirderLibraryEntry(), pThisGirder->GetGirderName());
      }
   }

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(GroupIndexType(0));
   CSplicedGirderData* pGirder = pGroup->GetGirder(0);
   const GirderLibraryEntry* pEntry = pGirder->GetGirderLibraryEntry();
   auto beamFactory = pEntry->GetBeamFactory();
   pgsTypes::SupportedBeamSpacings sbs = beamFactory->GetSupportedBeamSpacings();

   pgsTypes::SupportedBeamSpacing spacingType = m_BridgeDescription.GetGirderSpacingType();
   if (!beamFactory->IsSupportedBeamSpacing(spacingType))
   {
      // we don't have a valid spacing type, convert it
      if (m_BridgeDescription.UseSameGirderForEntireBridge())
      {
         GirderLibraryEntry::Dimensions dimensions = m_BridgeDescription.GetGirderLibraryEntry()->GetDimensions();

         const auto converted = RequireSpacing(beamFactory->ConvertBeamSpacing(dimensions, spacingType, m_BridgeDescription.GetGirderSpacing()));
         m_BridgeDescription.SetGirderSpacingType(converted.Type);
         m_BridgeDescription.SetGirderSpacing(converted.Spacing);
         m_BridgeDescription.SetGirderTopWidth(pgsTypes::twtSymmetric, converted.TopWidth, 0.0);
      }
      else
      {
         GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
         for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
         {
            CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
            GirderIndexType nGirders = pGroup->GetGirderCount();
            for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
            {
               CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
               GirderLibraryEntry::Dimensions dimensions = pGirder->GetGirderLibraryEntry()->GetDimensions();

               const auto converted = RequireSpacing(beamFactory->ConvertBeamSpacing(dimensions, spacingType, m_BridgeDescription.GetGirderSpacing()));
               if (grpIdx == 0 && gdrIdx == 0)
               {
                  m_BridgeDescription.SetGirderSpacingType(converted.Type);
                  m_BridgeDescription.SetGirderSpacing(converted.Spacing);
                  m_BridgeDescription.SetGirderTopWidth(pgsTypes::twtSymmetric, converted.TopWidth, 0.0);
               }

               if (gdrIdx != nGirders - 1)
               {
                  CGirderSpacingData2* pStartSpacing = pGroup->GetPier(pgsTypes::metStart)->GetGirderSpacing(pgsTypes::Ahead);
                  GroupIndexType spacingGrpIdx = pStartSpacing->GetSpacingGroupIndex(gdrIdx);
                  pStartSpacing->SetGirderSpacing(spacingGrpIdx, converted.Spacing);

                  CGirderSpacingData2* pEndSpacing = pGroup->GetPier(pgsTypes::metEnd)->GetGirderSpacing(pgsTypes::Back);
                  spacingGrpIdx = pEndSpacing->GetSpacingGroupIndex(gdrIdx);
                  pEndSpacing->SetGirderSpacing(spacingGrpIdx, converted.Spacing);
               }
               pGirder->SetTopWidth(pgsTypes::twtSymmetric, converted.TopWidth, 0, converted.TopWidth, 0);
            }
         }
      }

      m_BridgeDescription.CopyDown(false, false, true, false, false, false, false); // copy the joint spacing down to the individual span/pier level

      if (m_Specification.pEntry->GetPrestressLossCriteria().LossMethod != PrestressLossCriteria::LossMethodType::TIME_STEP)
      {
         // spacing type is a factor in the timeline... better update it
         CreatePrecastGirderBridgeTimelineEvents();
      }
   }
   else
   {
      auto spacing_type = m_BridgeDescription.GetGirderSpacingType();
      if ( IsJointSpacing(spacing_type) && !IsTopWidthSpacing(spacing_type))
      {
         // input is girder spacing, but should be joint width... get the girder width and subtract if from the girder spacing
         // the result will be the joint width

         // NOTE: The problem this code is correcting occur in versions prior to the TopWidth input for deck bulb tee and other similar girders,
         // therefore we don't have to worry that the widths of the girder section only give nominal values for these
         // girder types.
         const auto gdrSection = pEntry->CreateGirderSection();
         const Float64 width = Max(gdrSection->GetTopWidth().Total(), gdrSection->GetBottomWidth().Total());
         Float64 jointWidth = m_BridgeDescription.GetGirderSpacing() - width;
         jointWidth = IsZero(jointWidth) ? 0 : jointWidth;

         if ( 0 <= jointWidth )
         {
            m_BridgeDescription.SetGirderSpacing(jointWidth);
            m_BridgeDescription.CopyDown(false,false,IsBridgeSpacing(m_BridgeDescription.GetGirderSpacingType()),false,false,false,false); // copy the joint spacing down
         }
      }
   }

   // There was a bug in Version 4.0, in CBridgeDescGeneralPage::DoDataExchange(), that could cause
   // the top width type to be set to an invalid value. The invalid value was saved to file
   // and the following corrects the invalid value. The top width type was only set to
   // an invalid value for top width defined for the entire bridge, not girder by girder
   if (IsTopWidthSpacing(spacingType) && IsBridgeSpacing(spacingType))
   {
      // girder spacing is by top width and is defined at the bridge level.... this is the case
      // where the invalid data can come from

      // get the valid top width types
      std::vector<pgsTypes::TopWidthType> vSupportedTopWidthTypes = beamFactory->GetSupportedTopWidthTypes();

      // get the current value of the input
      pgsTypes::TopWidthType topWidthType;
      Float64 left, right;
      m_BridgeDescription.GetGirderTopWidth(&topWidthType, &left, &right);

      // see if the current value is valid
      auto found = std::find(vSupportedTopWidthTypes.cbegin(), vSupportedTopWidthTypes.cend(), topWidthType);
      if (found == vSupportedTopWidthTypes.end())
      {
         // the current top width is not a valid type
         // due to the nature of the bug and the top width type enum only being 3 elements
         // the only possible bad value is CenteredCG
         ATLASSERT(topWidthType == pgsTypes::twtCenteredCG);

         // the correct value should have been asymmetric so we make that change here
         topWidthType = pgsTypes::twtAsymmetric;

         // finally, fix the bridge
         m_BridgeDescription.SetGirderTopWidth(topWidthType, left, right);
      }
   }

   if (!beamFactory->IsSupportedGirderOrientation(m_BridgeDescription.GetGirderOrientation()))
   {
      m_BridgeDescription.SetGirderOrientation(beamFactory->ConvertGirderOrientation(m_BridgeDescription.GetGirderOrientation()));
   }
  
   // old alignment offset was read... copy it to all the piers
   if ( m_bUseTempAlignmentOffset )
   {
      m_BridgeDescription.SetAlignmentOffset(m_AlignmentOffset_Temp);
   }

   // make sure no library problems snuck in the back door.
   DealWithGirderLibraryChanges(true);

   // Deal with missing library entries
   bool bUpdateLibraryUsage = false;

   ConcreteLibrary& concLib = GetConcreteLibrary();
   ATLASSERT(concLib.GetMinCount() == 0); // did this change???

   GirderLibrary& gdrLib = GetGirderLibrary();
   IndexType nEntries    = gdrLib.GetCount();
   IndexType nMinEntries = gdrLib.GetMinCount();
   if ( nEntries < nMinEntries )
   {
      CString strMsg;
      strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."),gdrLib.GetDisplayName().c_str(),nMinEntries);
      notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, strMsg.GetString());
      for ( IndexType i = 0; i < (nMinEntries-nEntries); i++ )
      {
         gdrLib.NewEntry(gdrLib.GetUniqueEntryName().c_str());
      }

      bUpdateLibraryUsage = true;

      WBFL::Library::KeyListType keys;
      gdrLib.KeyList(keys);
      std::_tstring strGirderName = keys.front();
      if (m_BridgeDescription.UseSameGirderForEntireBridge())
      {
         m_BridgeDescription.SetGirderName(strGirderName.c_str());
      }
      else
      {
         GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
         for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
         {
            CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
            GroupIndexType nGirderTypeGroups = pGroup->GetGirderTypeGroupCount();
            for ( GroupIndexType girderTypeGroupIdx = 0; girderTypeGroupIdx < nGirderTypeGroups; girderTypeGroupIdx++ )
            {
               pGroup->SetGirderName(girderTypeGroupIdx,strGirderName.c_str());
            }
         }
      }
   }


   TrafficBarrierLibrary& tbLib = GetTrafficBarrierLibrary();
   nEntries    = tbLib.GetCount();
   nMinEntries = tbLib.GetMinCount();
   if ( nEntries < nMinEntries )
   {
      CString strMsg;
      strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."),tbLib.GetDisplayName().c_str(),nMinEntries);
      notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, strMsg.GetString());
      for ( IndexType i = 0; i < (nMinEntries-nEntries); i++ )
      {
         tbLib.NewEntry(tbLib.GetUniqueEntryName().c_str());
      }

      bUpdateLibraryUsage = true;

      WBFL::Library::KeyListType keys;
      tbLib.KeyList(keys);
      std::_tstring strBarrierName = keys.front();
      CRailingSystem* pLeftRailing = m_BridgeDescription.GetLeftRailingSystem();
      pLeftRailing->strExteriorRailing = strBarrierName;
      if ( pLeftRailing->bUseInteriorRailing )
      {
         pLeftRailing->strInteriorRailing = strBarrierName;
      }

      CRailingSystem* pRightRailing = m_BridgeDescription.GetRightRailingSystem();
      pRightRailing->strExteriorRailing = strBarrierName;
      if ( pRightRailing->bUseInteriorRailing )
      {
         pRightRailing->strInteriorRailing = strBarrierName;
      }
   }

   SpecLibrary* pSpecLib = GetSpecLibrary();
   nEntries    = pSpecLib->GetCount();
   nMinEntries = pSpecLib->GetMinCount();
   if ( nEntries < nMinEntries )
   {
      CString strMsg;
      strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."),pSpecLib->GetDisplayName().c_str(),nMinEntries);
      notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, strMsg.GetString());
      for ( IndexType i = 0; i < (nMinEntries-nEntries); i++ )
      {
         pSpecLib->NewEntry(pSpecLib->GetUniqueEntryName().c_str());
      }

      WBFL::Library::KeyListType keys;
      pSpecLib->KeyList(keys);
      std::_tstring strSpecName = keys.front();
      InitSpecification(strSpecName);
   }

   RatingLibrary* pRatingLib = GetRatingLibrary();
   nEntries    = pRatingLib->GetCount();
   nMinEntries = pRatingLib->GetMinCount();
   if ( nEntries < nMinEntries )
   {
      CString strMsg;
      strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."),pRatingLib->GetDisplayName().c_str(),nMinEntries);
      notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, strMsg.GetString());
      for ( IndexType i = 0; i < (nMinEntries-nEntries); i++ )
      {
         pRatingLib->NewEntry(pRatingLib->GetUniqueEntryName().c_str());
      }

      WBFL::Library::KeyListType keys;
      pRatingLib->KeyList(keys);
      std::_tstring strSpecName = keys.front();
      InitRatingSpecification(strSpecName);
   }

   GET_IFACE(IDocumentType, pDocType);
   if (pDocType->IsPGSpliceDocument())
   {
      DuctLibrary* pDuctLibrary = GetDuctLibrary();
      nEntries = pDuctLibrary->GetCount();
      nMinEntries = pDuctLibrary->GetMinCount();
      if (nEntries < nMinEntries)
      {
         for (IndexType i = 0; i < (nMinEntries - nEntries); i++)
         {
            pDuctLibrary->NewEntry(pDuctLibrary->GetUniqueEntryName().c_str());
         }


         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         CString strMsg;
         strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."), pDuctLibrary->GetDisplayName().c_str(), nMinEntries);

         pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Library.DefaultEntries"), strMsg));

         bUpdateLibraryUsage = true;

         WBFL::Library::KeyListType keys;
         pDuctLibrary->KeyList(keys);
         std::_tstring strDuctName = keys.front();
         GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
         for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
         {
            CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
            GirderIndexType nGirders = pGroup->GetGirderCount();
            for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
            {
               CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
               CPTData* pPTData = pGirder->GetPostTensioning();
               DuctIndexType nDucts = pPTData->GetDuctCount();
               for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
               {
                  CDuctData* pDuct = pPTData->GetDuct(ductIdx);
                  pDuct->Name = strDuctName;
               }
            }
         }
      }
   }

   if (refactored_spec_library_parameters.HasOldHaulTruck())
   {
      UpdateHaulTruck(refactored_spec_library_parameters.GetOldHaulTruck());
   }

   HaulTruckLibrary* pHaulTruckLibrary = GetHaulTruckLibrary();
   nEntries = pHaulTruckLibrary->GetCount();
   nMinEntries = pHaulTruckLibrary->GetMinCount();
   if ( nEntries < nMinEntries )
   {
      for ( IndexType i = 0; i < (nMinEntries-nEntries); i++ )
      {
         pHaulTruckLibrary->NewEntry(pHaulTruckLibrary->GetUniqueEntryName().c_str());
      }

      GET_IFACE(IEAFStatusCenter, pStatusCenter);
      CString strMsg;
      strMsg.Format(_T("The %s library needs at least %d entries. Default entries have been created."), pHaulTruckLibrary->GetDisplayName().c_str(), nMinEntries);

      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Library.DefaultEntries"), strMsg));

      bUpdateLibraryUsage = true;

      WBFL::Library::KeyListType keys;
      pHaulTruckLibrary->KeyList(keys);
      std::_tstring strHaulTruckName = keys.front();
      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               pSegment->HandlingData.HaulTruckName = strHaulTruckName;
            }
         }
      }
   }

   LiveLoadLibrary* pLiveLoadLib = GetLiveLoadLibrary();
   ATLASSERT(pLiveLoadLib->GetMinCount() == 0); // did this change???

   if ( bUpdateLibraryUsage )
   {
      ReleaseBridgeLibraryEntries();
      UseBridgeLibraryEntries();
   }

   RepairMissingBridgeLibraryEntries();

   // Files from before the curves were fitted again when the curing time changed can have a curve for another age
   if (m_Specification.pEntry && m_Specification.pEntry->GetPrestressLossCriteria().LossMethod == PrestressLossCriteria::LossMethodType::TIME_STEP)
   {
      if (0 < CStrengthCurveFitter(m_BridgeDescription, m_Specification.pEntry->GetPrestressLossCriteria().TimeDependentConcreteModel).Refit())
      {
         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Concrete.StrengthCurveFittedAgain"), _T("The curing time was changed after the concrete strength curves were fitted. The curves have been fitted again, so they have the initial strength at the end of the curing time and f'c at 28 days. Check the time-dependent properties of the concrete.")));
      }
   }

   GirderLibrary& girderLibrary = GetGirderLibrary();
   WBFL::Library::KeyListType keyList;
   girderLibrary.KeyList(keyList);
   for (const auto& key : keyList)
   {
      const WBFL::Library::LibraryEntry* pEntry = girderLibrary.FindEntry(key.c_str());
      const GirderLibraryEntry* pGirderEntry = (GirderLibraryEntry*)pEntry;
      if (0 < pGirderEntry->GetRefCount())
      {
         // this girder type is in use
         auto beamFactory = pGirderEntry->GetBeamFactory();

         auto compatibility = std::dynamic_pointer_cast<PGS::Beams::BeamFactoryCompatibility>(beamFactory);
         if (compatibility)
         {
            // the beam factory wants to do compatibility updates
            compatibility->UpdateBridgeModel(&m_BridgeDescription, pGirderEntry);
         }
      }
   }

   SpecificationChanged(false);  
   RatingSpecificationChanged(false);

   CString strBadLoads = m_LoadManager.FixBadLoads();
   if ( !strBadLoads.IsEmpty() )
   {
      CString strMsg;
      strMsg.Format(_T("%s\r\n\r\nSee Status Center for Details"),strBadLoads);
      notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, strMsg.GetString());
      GET_IFACE(IEAFStatusCenter,pStatusCenter);
      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Load.NotLoaded"), strBadLoads));

      GET_IFACE(IEAFDocument,pDoc);
      pDoc->SetModified();
   }

   if (IsNonstructuralDeck(m_BridgeDescription.GetDeckDescription()->GetDeckType()))
   {
      CPierData2* pPier = m_BridgeDescription.GetPier(0);
      bool bBCChanged = false;
      while (pPier != nullptr)
      {
         if (pPier->IsBoundaryPier())
         {
            pgsTypes::BoundaryConditionType bc = pPier->GetBoundaryConditionType();
            if (!IsNoDeckBoundaryCondition(bc))
            {
               pgsTypes::BoundaryConditionType newBC = GetNoDeckBoundaryCondition(bc);
               pPier->SetBoundaryConditionType(newBC);

               CString strMsg;
               strMsg.Format(_T("The \"%s\" boundary condition at %s is not compatible with the bridge model. The boundary condition has been changed to \"%s\"."), 
                  CPierData2::AsString(bc),
                  LABEL_PIER_EX(pPier->IsAbutment(), pPier->GetIndex()),
                  CPierData2::AsString(newBC,true)
                  );
               GET_IFACE(IEAFStatusCenter, pStatusCenter);
               pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Pier.BoundaryConditionChanged"), strMsg, PGS::MakePierLocation(pPier->GetIndex(), PIERDLG_PAGE_CONNECTIONS)));

               GET_IFACE(IEAFDocument, pDoc);
               pDoc->SetModified();

               bBCChanged = true;
            }
         }

         CSpanData2* pSpan = pPier->GetNextSpan();
         if (pSpan)
         {
            pPier = pSpan->GetNextPier();
         }
         else
         {
            pPier = nullptr;
         }
      }

      if ( bBCChanged )
      {
         notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, _T("Some boundary conditions were not compatible with the bridge model. The boundary conditions have been updated. See Status Center for more information."));
      }
   }

   // Check if version 3.1 fillet data was read and corrected
   if (m_BridgeDescription.WasVersion3_1FilletRead() && m_BridgeDescription.GetDeckDescription()->GetDeckType() != pgsTypes::sdtNone)
   {
      Float64 fillet = m_BridgeDescription.GetFillet();
      GET_IFACE(IEAFDisplayUnits, pDisplayUnits);
      CString strMsg;
      strMsg.Format(_T("Multiple fillet values were input in this file and are no longer supported in this version of PGSuper. The max value will be used. A single fillet value of %s will be set for the entire bridge.\r\n\r\nSee Status Center for Details"), ::FormatDimension(fillet,pDisplayUnits->GetComponentDimUnit()));
      GET_IFACE(IEAFStatusCenter, pStatusCenter);
      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Deck.OneFillet"), strMsg, PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_DECK)));
   }

   if (pDocType->IsPGSpliceDocument() && m_BridgeDescription.GetHaunchInputDepthType() == pgsTypes::hidACamber && m_BridgeDescription.GetDeckDescription()->GetDeckType() != pgsTypes::sdtNone)
   {
      // Before version bridedesc 15 PGSplice used the slab offset to define the haunch. This is no longer supported. Need to convert
      // old "A" data to direct haunch input. First convert to per each, then try to condense
      pgsTypes::HaunchInputLocationType hlt = pgsTypes::hilPerEach;

      // Use conversion tool. attempt to match "A" input with a linear end-to-end fit
      HaunchDepthInputConversionTool conversionTool(&m_BridgeDescription,m_pBroker,true);
      auto convPair = conversionTool.ConvertToDirectHaunchInput(hlt, pgsTypes::hltAlongSegments, pgsTypes::hidAtEnds);

      bool didCondense = conversionTool.CondenseDirectHaunchInput(&(convPair.second)); // try to condense

      m_BridgeDescription.CopyHaunchSettings(convPair.second, false);

      CString strMsg(_T("Definition of haunch depths using the slab offset method is no longer supported in PGSplice. Haunch input data has been converted to the direct input method. A Geometry Control Event has been added to the timeline at the Open to Traffic event. It is very likely that this has changed haunch loads slightly, and thus dead load responses. It is also likely that roadway elevation checks will be changed significantly. Please review haunch dead loads and finished elevation checks accordingly."));
      GET_IFACE(IEAFStatusCenter,pStatusCenter);
      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Deck.HaunchConverted"), strMsg, PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_DECK)));

      // Another change made in version 8 was to have the option to use haunch depths when computing composite section properties. This was
      // only allowed in PGSuper prior to this. Look at the setting in the spec entry and alert the user if haunch is now used in section props.
      const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
      if (haunch_criteria.HaunchAnalysisSectionPropertiesType != pgsTypes::hspZeroHaunch)
      {
         CString msg;
         if (pgsTypes::hspConstFilletDepth == haunch_criteria.HaunchAnalysisSectionPropertiesType)
         {
            msg = _T("a constant haunch depth equal to the fillet value. ");
         }
         else if (pgsTypes::hspDetailedDescription == haunch_criteria.HaunchAnalysisSectionPropertiesType)
         {
            msg = _T(" explicit haunch depths that are input directly on the Haunch Description dialog. ");
         }

         CString strMsg(_T("Previous versions of PGSplice always assumed a zero haunch depth when computing composite structural section properties regardless of settings in the project criteria. The project criteria setting is now considered and will now compute properties based "));
         strMsg += msg;
         strMsg += CString(_T("This will likely change analysis results compared to the prior version.  Please review composite section properties and responses accordingly. "));
         strMsg += CString(_T("\nIf desired, you can change back to the original setting by editing the Project Criteria and selecting the Ignore Haunch option."));
         pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Deck.HaunchInSectionProperties"), strMsg, PGS::MakeLocation(PGS::InputPart::ProjectCriteria)));
      }
   }

   CorrectTemporaryStrandUsage();

   // The UI was allowing some invalid pier connection geometry. The code that follows checks for the invalid geometry and fixes it.
   // If the input is altered, a warning is posted to the status center.
   PierIndexType nPiers = m_BridgeDescription.GetPierCount();
   for (PierIndexType pierIdx = 1; pierIdx < nPiers - 1; pierIdx++)
   {
      CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);

      if (pPier->GetPrevSpan())
      {
         auto [brgOffset,brgOffsetMeasure] = pPier->GetBearingOffset(pgsTypes::Back, true);
         auto [endDist, endDistMeasure] = pPier->GetGirderEndDistance(pgsTypes::Back, true);
         if (brgOffset < endDist)
         {
            pPier->SetGirderEndDistance(pgsTypes::Back, brgOffset, endDistMeasure);
            CString strMsg;
            strMsg.Format(_T("End Distance was greater than Bearing Offset on the Back side of Pier %s. The End Distance was changed to match the Bearing Offset. Review Pier %s connection geometry."), LABEL_PIER(pierIdx), LABEL_PIER(pierIdx));
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Pier.EndDistanceChanged"), strMsg, PGS::MakePierLocation(pierIdx, PIERDLG_PAGE_CONNECTIONS)));
         }
      }

      if (pPier->GetNextSpan())
      {
         auto [brgOffset,brgOffsetMeasure] = pPier->GetBearingOffset(pgsTypes::Ahead, true);
         auto [endDist, endDistMeasure] = pPier->GetGirderEndDistance(pgsTypes::Ahead, true);
         if (brgOffset < endDist)
         {
            pPier->SetGirderEndDistance(pgsTypes::Ahead, brgOffset, endDistMeasure);
            CString strMsg;
            strMsg.Format(_T("End Distance was greater than Bearing Offset on the Ahead side of Pier %s. The End Distance was changed to match the Bearing Offset. Review Pier %s connection geometry."), LABEL_PIER(pierIdx), LABEL_PIER(pierIdx));
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Pier.EndDistanceChanged"), strMsg, PGS::MakePierLocation(pierIdx, PIERDLG_PAGE_CONNECTIONS)));
         }
      }
   }

   ValidateBridgeModel();

   CHECK(AssertValid());

   // make sure default bearing data is as up to date as possible
   UpgradeBearingData();

   // Set pier labeling. This data is also in the BridgeAgent, but we use static members in the pgsPierLabel class for performance
   pgsPierLabel::SetPierLabelSettings(m_BridgeDescription.GetDisplayStartSupportType(), m_BridgeDescription.GetDisplayEndSupportType(), m_BridgeDescription.GetDisplayStartingPierNumber());

   // The entries of the master library can break rules that the ones in the file didn't, so the file isn't to blame
   if (bLibraryEntriesReplaced) m_InputRuleSet = PGS::InputRuleSet::None;
   RequireInputFromProgram();

   Fire_BridgeChanged();

   // From here on a change to a library entry is an edit of the project. It can't be one while the project is loaded: an edit checks the
   // bridge and tells the agents of it, and the bridge isn't complete before this.
   m_pLibMgr->SetChangeHandler([this](const auto& name, const auto& change) { ChangeLibraries(name, change); });

   return (the_conflict_list.AreThereAnyConflicts() ? WBFL::EAF::Broker::LoadResult::Modified : WBFL::EAF::Broker::LoadResult::Success);
}

void CProjectAgentImp::RequireInputFromProgram() const
{
   const auto errors = PGS::InputRuleSet::GetErrorsNotFromProgram(m_Edits.GetValidationReport(), m_InputRuleSet);
   if (!errors.HasErrors()) return; // other problems are listed in the Status Center (ValidationStatus)

   constexpr IndexType MaxErrors = 10;
   std::_tstring message(_T("The file can't be opened. It has input that isn't valid, and that the program doesn't save. The file was changed by something else, or it is damaged."));
   WBFL::System::ContextFields context;
   IndexType nErrors = 0;
   for (const auto& entry : errors.GetEntries())
   {
      if (nErrors++ < MaxErrors) message += _T("\n- ") + entry.Message;
      context.push_back({ _T("rule"), entry.Rule });
   }
   if (MaxErrors < nErrors) message += std::format(_T("\n- and {} more"), nErrors - MaxErrors);
   PGS_THROW_INPUT(FileNotFromProgram, message, context);
}

void CProjectAgentImp::Save(WBFL::System::IStructuredSave* pNativeStrSave)
{
   // The internal save pipeline below (library manager, psgLib data-model Save calls) is still
   // COM-typed, so use the WBFLTools persistence shim until that object graph is migrated too.
   CComPtr<::IStructuredSave> pStrSave = WBFL::Tools::WrapAsCom(pNativeStrSave);

   HRESULT hr = S_OK;

   GET_IFACE( IEAFProgress, pProgress );
   WBFL::EAF::AutoProgress ap(pProgress);

   //
   // Save the library data first
   // Want to save only entries that are project-specific (not read-only) and 
   // entries which are referenced. Do this by creating a temp copy of the library
   // with only these entries
   psgLibraryManager temp_manager;
   psglibMakeSaveableCopy(*m_pLibMgr, &temp_manager);


   pProgress->UpdateMessage( _T("Saving the Project Libraries") );
   CStructuredSave save( pStrSave );
   temp_manager.SaveMe( &save );

   // A project that isn't complete must not replace the user's file
   STRSTG_SAVE( hr, pStrSave, pProgress );
   if ( FAILED(hr) )
   {
      WBFL_THROW(WBFL::System::XStructuredSave, BadWrite, { { _T("hresult"), std::format(_T("0x{:08X}"), static_cast<unsigned long>(hr)) } });
   }
}

void CProjectAgentImp::CorrectTemporaryStrandUsage()
{
   // The girder dialog doesn't allow pretensioned temporary strands in a precambered girder, but scripts and imports could
   // make them, so files can have them.
   std::_tstring strSegments;
   const GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for (GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++)
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      const GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         const SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
         {
            if (pGirder->GetSegment(segIdx)->CorrectTemporaryStrandUsage())
            {
               if (!strSegments.empty()) strSegments += _T("; ");
               strSegments += SEGMENT_LABEL(CSegmentKey(grpIdx, gdrIdx, segIdx));
            }
         }
      }
   }

   if (strSegments.empty()) return;

   CString strMsg;
   strMsg.Format(_T("Temporary strands must be post-tensioned when girders are precambered. The temporary strands have been changed from pretensioned to post-tensioned immediately before lifting in: %s."), strSegments.c_str());
   GET_IFACE(IEAFStatusCenter, pStatusCenter);
   pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Girder.TemporaryStrandsPostTensioned"), strMsg));

   GET_IFACE(IEAFDocument, pDoc);
   pDoc->SetModified();
}

void CProjectAgentImp::ValidateStrands(const CSegmentKey& segmentKey,CPrecastSegmentData* pSegment,bool fromLibrary)
{
   if (IsDirectStrandModel(pSegment->Strands.GetStrandDefinitionType()))
   {
      // user defined strands don't use strand information from the library
      return;
   }

   std::_tstring segmentLabel = SEGMENT_LABEL(segmentKey);

   const GirderLibraryEntry* pGirderEntry = pSegment->GetGirder()->GetGirderLibraryEntry();
   // If library entry forbids offset, reset vertical adjustment of harped strands to zero (default). This will partially avoid getting
   // bad data into input when adjustment is turned back on. No need to tell user
   // Bug: This however, does not handle the case when tighter offsets limits are input into library than are set in project data.
   //      Catching this would be considerably more work.
   if (pSegment->Strands.GetAdjustableStrandType() == pgsTypes::asHarped)
   {
      if (!pGirderEntry->IsVerticalAdjustmentAllowedEnd() && pSegment->Strands.GetHarpStrandOffsetMeasurementAtEnd() != hsoLEGACY)
      {
         pSegment->Strands.SetHarpStrandOffsetAtEnd(pgsTypes::metStart,0.0);
         pSegment->Strands.SetHarpStrandOffsetAtEnd(pgsTypes::metEnd,  0.0);
         pSegment->Strands.SetHarpStrandOffsetMeasurementAtEnd(hsoLEGACY);
      }

      if (!pGirderEntry->IsVerticalAdjustmentAllowedHP() && pSegment->Strands.GetHarpStrandOffsetMeasurementAtHarpPoint() != hsoLEGACY)
      {
         pSegment->Strands.SetHarpStrandOffsetAtHarpPoint(pgsTypes::metStart,0.0);
         pSegment->Strands.SetHarpStrandOffsetAtHarpPoint(pgsTypes::metEnd,  0.0);
         pSegment->Strands.SetHarpStrandOffsetMeasurementAtHarpPoint(hsoLEGACY);
      }
   }
   else
   {
      if (!pGirderEntry->IsVerticalAdjustmentAllowedStraight() && pSegment->Strands.GetHarpStrandOffsetMeasurementAtEnd() != hsoLEGACY)
      {
         pSegment->Strands.SetHarpStrandOffsetAtEnd(pgsTypes::metStart,0.0);
         pSegment->Strands.SetHarpStrandOffsetAtEnd(pgsTypes::metEnd,  0.0);
         pSegment->Strands.SetHarpStrandOffsetMeasurementAtEnd(hsoLEGACY);
      }
   }

   // There are many, many ways that strand data can get hosed if a library entry is changed for an existing project. 
   // If strands no longer fit as original, zero them out and inform user.
   bool clean = true;
   if (pSegment->Strands.GetStrandDefinitionType() == pgsTypes::sdtDirectSelection )
   {
      // Direct Fill
      bool vst = IsValidStraightStrandFill(pSegment->Strands.GetDirectStrandFillStraight(), pGirderEntry);
      bool vhp = IsValidHarpedStrandFill(pSegment->Strands.GetDirectStrandFillHarped(), pGirderEntry);
      bool vtp = IsValidTemporaryStrandFill(pSegment->Strands.GetDirectStrandFillTemporary(), pGirderEntry);

      if ( !(vst&&vhp&&vtp) )
      {
         std::_tstring msg(std::_tstring(SEGMENT_LABEL(segmentKey)) + _T("Direct filled strands no longer fit in girder because library entry changed. All strands were removed."));
         AddSegmentStatusItem(segmentKey, _T("PGS.Girder.StrandsRemoved"), msg);

         clean = false;
         pSegment->Strands.ResetPrestressData();
      }

      // Check validity of debond data for direct filled strands
      bool debond_changed(false);
      auto vDebond(pSegment->Strands.GetDebonding(pgsTypes::Straight));
      if ( !vDebond.empty() )
      {
         StrandIndexType nStrandCoordinates = pGirderEntry->GetNumStraightStrandCoordinates();

         // Make sure selected strands are filled and debondable
         std::vector<CDebondData>::iterator it(vDebond.begin());
         std::vector<CDebondData>::iterator itend(vDebond.end());
         while(it!=itend)
         {
            bool can_db = true;

            // Get strand index and check if debonded strand is actually filled
            if( ! pSegment->Strands.GetDirectStrandFillStraight()->IsStrandFilled( it->strandTypeGridIdx ) )
            {
               can_db = false;
            }

            // Make sure strand fits in grid
            if (it->strandTypeGridIdx >= nStrandCoordinates)
            {
               can_db = false;
            }

            if (can_db)
            {
               // Check if strand can be debonded
               Float64 start_x,start_y,end_x,end_y;
               pGirderEntry->GetStraightStrandCoordinates(it->strandTypeGridIdx, &start_x, &start_y, &end_x, &end_y, &can_db);
            }

            if(!can_db)
            {
               // Erase invalid debond
               vDebond.erase(it);

               debond_changed = true;

               // restart loop
               it    = vDebond.begin();
               itend = vDebond.end();
            }
            else
            {
               it++;
            }
         }

         if (debond_changed)
         {
            pSegment->Strands.SetDebonding(pgsTypes::Straight,vDebond);
         }

         clean &= !debond_changed;

         if (fromLibrary && debond_changed) // no message if strands where trimmed in project due to a strand reduction
         {
            std::_tostringstream msg;
            msg << segmentLabel << _T(" specified debonding that is not allowed by the library entry. The invalid debond regions were removed.");
            auto message = msg.str();
            AddSegmentStatusItem(segmentKey, _T("PGS.Girder.DebondingRemoved"), message);
         }
      }
   }
   else
   {
      if (pSegment->Strands.GetStrandDefinitionType() == pgsTypes::sdtTotal )
      {
         // make sure number of strands fits library
         const auto count = pGirderEntry->GetPermStrandDistribution(pSegment->Strands.GetStrandCount(pgsTypes::Permanent));

         if (!count || pSegment->Strands.GetStrandCount(pgsTypes::Straight) != count->Straight || pSegment->Strands.GetStrandCount(pgsTypes::Harped) != count->Harped)
         {
            std::_tostringstream msg;
            msg << segmentLabel << _T(": ") << pSegment->Strands.GetStrandCount(pgsTypes::Permanent)<<_T(" permanent strands no longer valid because library entry changed. All strands were removed.");
            AddSegmentStatusItem(segmentKey, _T("PGS.Girder.StrandsRemoved"), msg.str());

            clean = false;
            pSegment->Strands.ResetPrestressData();
         }
      }
      else if (pSegment->Strands.GetStrandDefinitionType() == pgsTypes::sdtStraightHarped ) // input is by straight/harped
      {
         bool vst = pGirderEntry->IsValidNumberOfStraightStrands(pSegment->Strands.GetStrandCount(pgsTypes::Straight));
         bool vhp = pGirderEntry->IsValidNumberOfHarpedStrands(pSegment->Strands.GetStrandCount(pgsTypes::Harped));

         if ( !(vst&&vhp) )
         {
            std::_tostringstream msg;
            msg << segmentLabel << _T(": ") << pSegment->Strands.GetStrandCount(pgsTypes::Straight) <<_T(" straight, ") << pSegment->Strands.GetStrandCount(pgsTypes::Harped) << _T(" harped strands is no longer valid because library entry changed. All strands were removed.");
            AddSegmentStatusItem(segmentKey, _T("PGS.Girder.StrandsRemoved"), msg.str());

            clean = false;
            pSegment->Strands.ResetPrestressData();
         }
      }
      else
      {
         ATLASSERT(false); // should never get here
      }

      // Temporary Strands
      bool vhp = pGirderEntry->IsValidNumberOfTemporaryStrands(pSegment->Strands.GetStrandCount(pgsTypes::Temporary));
      if ( !vhp )
      {
         std::_tostringstream msg;
         msg<< segmentLabel << _T(": ") << pSegment->Strands.GetStrandCount(pgsTypes::Temporary) << _T(" temporary strands are no longer valid because library entry changed. All temporary strands were removed.");
         AddSegmentStatusItem(segmentKey, _T("PGS.Girder.TemporaryStrandsRemoved"), msg.str());

         clean = false;
         pSegment->Strands.ResetPrestressData();
      }

      // Debond information for sequentially filled strands
      if (clean)
      {
         // check validity of debond data - this can come from library, or project changes
         auto vDebond(pSegment->Strands.GetDebonding(pgsTypes::Straight));
         if ( !vDebond.empty() )
         {
            StrandIndexType nStrandCoordinates = pGirderEntry->GetNumStraightStrandCoordinates();

            // first build list of debondable strand grid indices
            std::vector<bool> debonds;
            debonds.reserve(nStrandCoordinates);

            StrandIndexType gridIndex = 0;
            while (gridIndex < nStrandCoordinates)
            {
               Float64 start_x,start_y,end_x,end_y;
               bool can_db;
               pGirderEntry->GetStraightStrandCoordinates(gridIndex, &start_x, &start_y, &end_x, &end_y, &can_db);

               debonds.push_back(can_db);
               gridIndex++;
            }
            
            // now walk list to see if we have only debonded valid strands
            bool debond_changed = false;
            std::vector<CDebondData>::iterator iter(vDebond.begin());
            std::vector<CDebondData>::iterator end(vDebond.end());
            for ( ; iter != end;  )
            {
               bool good=true;
               CDebondData& debond_info = *iter;

               if (debond_info.strandTypeGridIdx < nStrandCoordinates)
               {
                  good = debonds.at(debond_info.strandTypeGridIdx);
               }
               else
               {
                  good = false; // strand out of range
               }

               if (!good)
               {
                  // remove invalid debonding
                  debond_changed=true;
                  iter = vDebond.erase(iter);
                  end = vDebond.end();
               }
               else
               {
                  iter++;
               }
            }

            if (debond_changed)
            {
               pSegment->Strands.SetDebonding(pgsTypes::Straight,vDebond);
            }

            clean &= !debond_changed;

            if (fromLibrary && debond_changed) // no message if strands where trimmed in project due to a strand reduction
            {
               std::_tostringstream msg;
               msg << segmentLabel << _T(" specified debonding that is not allowed by the library entry. The invalid debond regions were removed.");
               AddSegmentStatusItem(segmentKey, _T("PGS.Girder.DebondingRemoved"), msg.str());
            }
         }
      }
   }

   if (clean)
   {
      // clear out status items on a clean pass, because we made them
      RemoveSegmentStatusItems(segmentKey);
   }
}

//////////////////////////////////////////////////////////////////////
// IProjectProperties
LPCTSTR CProjectAgentImp::GetBridgeName() const
{
   return m_Properties.BridgeName.c_str();
}

void CProjectAgentImp::SetBridgeName(LPCTSTR name)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bridge name"));

   if ( m_Properties.BridgeName != name )
   {
      m_Properties.BridgeName = name;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetBridgeID() const
{
   return m_Properties.BridgeID.c_str();
}

void CProjectAgentImp::SetBridgeID(LPCTSTR bid)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bridge ID"));

   if ( m_Properties.BridgeID != bid )
   {
      m_Properties.BridgeID = bid;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetJobNumber() const
{
   return m_Properties.JobNumber.c_str();
}

void CProjectAgentImp::SetJobNumber(LPCTSTR jid)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set job number"));

   if ( m_Properties.JobNumber != jid )
   {
      m_Properties.JobNumber = jid;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetEngineer() const
{
   return m_Properties.Engineer.c_str();
}

void CProjectAgentImp::SetEngineer(LPCTSTR eng)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set engineer"));

   if ( m_Properties.Engineer != eng )
   {
      m_Properties.Engineer = eng;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetCompany() const
{
   return m_Properties.Company.c_str();
}

void CProjectAgentImp::SetCompany(LPCTSTR company)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set company"));

   if ( m_Properties.Company != company )
   {
      m_Properties.Company = company;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetComments() const
{
   return m_Properties.Comments.c_str();
}

void CProjectAgentImp::SetComments(LPCTSTR comments)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set comments"));

   if ( m_Properties.Comments != comments )
   {
      m_Properties.Comments = comments;
      Fire_ProjectPropertiesChanged();
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// IEnviroment
//
pgsTypes::ExposureCondition CProjectAgentImp::GetExposureCondition() const
{
   return m_Environment.ExposureCondition;
}

void CProjectAgentImp::SetExposureCondition(pgsTypes::ExposureCondition newVal)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set exposure condition"));

   if ( m_Environment.ExposureCondition != newVal )
   {
      m_Environment.ExposureCondition = newVal;
      Fire_ExposureConditionChanged();
   }

   edit.Commit();
}

pgsTypes::ClimateCondition CProjectAgentImp::GetClimateCondition() const
{
    return m_Environment.ClimateCondition;
}

void CProjectAgentImp::SetClimateCondition(pgsTypes::ClimateCondition newVal)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set climate condition"));

    if (m_Environment.ClimateCondition != newVal)
    {
        m_Environment.ClimateCondition = newVal;
        Fire_ClimateConditionChanged();
    }

   edit.Commit();
}

Float64 CProjectAgentImp::GetRelHumidity() const
{
   return m_Environment.RelHumidity;
}

void CProjectAgentImp::SetRelHumidity(Float64 newVal)
{
   m_Check.InRange(newVal, 0, 100, _T("relative humidity"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set rel humidity"));

   if ( !IsEqual( m_Environment.RelHumidity, newVal ) )
   {
      m_Environment.RelHumidity = newVal;
      Fire_RelHumidityChanged();
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// IRoadwayData
//
void CProjectAgentImp::SetAlignmentData2(const AlignmentData2& data)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set alignment"));

   if ( m_AlignmentData2 != data )
   {
      m_AlignmentData2 = data;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

const AlignmentData2& CProjectAgentImp::GetAlignmentData2() const
{
   return m_AlignmentData2;
}

void CProjectAgentImp::SetProfileData2(const ProfileData2& data)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set profile"));

   if ( m_ProfileData2 != data )
   {
      m_ProfileData2 = data;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

const ProfileData2& CProjectAgentImp::GetProfileData2() const
{
   return m_ProfileData2;
}

void CProjectAgentImp::SetRoadwaySectionData(const RoadwaySectionData& data)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set roadway section data"));

   if ( m_RoadwaySectionData != data )
   {
      m_RoadwaySectionData = data;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

const RoadwaySectionData& CProjectAgentImp::GetRoadwaySectionData() const
{
   return m_RoadwaySectionData;
}

////////////////////////////////////////////////////////////////////////
// IBridgeDescription
const CBridgeDescription2* CProjectAgentImp::GetBridgeDescription() const
{
   return &m_BridgeDescription;
}

void CProjectAgentImp::SetBridgeDescription(const CBridgeDescription2& desc)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bridge description"));

   ASSERT(desc.IsValidBridge());

   if ( m_BridgeDescription != desc )
   {
      CBridgeLibraryEntryScope entries(*this);

      m_BridgeDescription = desc; // make an assignment... copies everything including IDs and Indices
      m_BridgeDescription.AddMissingCastLongitudinalJointEvent();
      m_LoadManager.SetTimelineManager(m_BridgeDescription.GetTimelineManager());

      entries.UseAgain();

      Fire_BridgeChanged();
   }

   edit.Commit();
}

const CDeckDescription2* CProjectAgentImp::GetDeckDescription() const
{
   return m_BridgeDescription.GetDeckDescription();
}

void CProjectAgentImp::SetDeckDescription(const CDeckDescription2& deck)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set deck description"));

   if ( deck != (*m_BridgeDescription.GetDeckDescription()) )
   {
      m_BridgeDescription.GetDeckDescription()->CopyDeckData(&deck);
      m_BridgeDescription.AddMissingCastLongitudinalJointEvent();
      Fire_BridgeChanged();
   }

   edit.Commit();
}

SpanIndexType CProjectAgentImp::GetSpanCount() const
{
   return m_BridgeDescription.GetSpanCount();
}

const CSpanData2* CProjectAgentImp::GetSpan(SpanIndexType spanIdx) const
{
   return m_BridgeDescription.GetSpan(spanIdx);
}

void CProjectAgentImp::SetSpan(SpanIndexType spanIdx,const CSpanData2& spanData)
{
   m_Check.Span(spanIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set span"));

   if ( *m_BridgeDescription.GetSpan(spanIdx) != spanData )
   {
      CBridgeLibraryEntryScope entries(*this);

      // copy the data, don't alter ID or Index
      m_BridgeDescription.GetSpan(spanIdx)->CopySpanData(&spanData);
      
      entries.UseAgain();

      Fire_BridgeChanged();
   }

   edit.Commit();
}

GroupIndexType CProjectAgentImp::GetGirderGroupCount() const
{
   return m_BridgeDescription.GetGirderGroupCount();
}

const CGirderGroupData* CProjectAgentImp::GetGirderGroup(GroupIndexType grpIdx) const
{
   return m_BridgeDescription.GetGirderGroup(grpIdx);
}

PierIndexType CProjectAgentImp::GetPierCount() const
{
   return m_BridgeDescription.GetPierCount();
}

const CPierData2* CProjectAgentImp::GetPier(PierIndexType pierIdx) const
{
   return m_BridgeDescription.GetPier(pierIdx);
}

const CPierData2* CProjectAgentImp::FindPier(PierIDType pierID) const
{
   return m_BridgeDescription.FindPier(pierID);
}

void CProjectAgentImp::SetPierByIndex(PierIndexType pierIdx,const CPierData2& pierData)
{
   m_Check.Pier(pierIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set pier"));

   if ( *m_BridgeDescription.GetPier(pierIdx) != pierData )
   {
      CBridgeLibraryEntryScope entries(*this);
      
      // Copy data only, don't alter ID or Index
      auto* pPier = m_BridgeDescription.GetPier(pierIdx);
      if (pierData.GetBridgeDescription())
      {
         pPier->CopyPierData(&pierData);
      }
      else
      {
         // A copy of a pier that isn't in a bridge doesn't know how the segments are connected (it always has continuous segments),
         // and CopyPierData would take the connection types without changing the segments and the timeline to match them.
         // The connection of the segments stays as it is and the boundary condition is set with the function that updates the timeline.
         CPierData2 data(pierData);
         if (pPier->IsBoundaryPier())
         {
            const auto boundaryCondition = data.GetBoundaryConditionType();
            data.SetBoundaryConditionType(pPier->GetBoundaryConditionType());
            pPier->CopyPierData(&data);
            pPier->SetBoundaryConditionType(boundaryCondition);
         }
         else
         {
            data.SetSegmentConnectionType(pPier->GetSegmentConnectionType(), INVALID_INDEX);
            pPier->CopyPierData(&data);
         }
      }

      entries.UseAgain();
      
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetPierByID(PierIDType pierID,const CPierData2& pierData)
{
   m_Check.PierID(pierID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set pier"));

   const CPierData2* pPier = FindPier(pierID);
   SetPierByIndex(pPier->GetIndex(),pierData);

   edit.Commit();
}

SupportIndexType CProjectAgentImp::GetTemporarySupportCount() const
{
   return m_BridgeDescription.GetTemporarySupportCount();
}

const CTemporarySupportData* CProjectAgentImp::GetTemporarySupport(SupportIndexType tsIdx) const
{
   return m_BridgeDescription.GetTemporarySupport(tsIdx);
}

const CTemporarySupportData* CProjectAgentImp::FindTemporarySupport(SupportIDType tsID) const
{
   return m_BridgeDescription.FindTemporarySupport(tsID);
}

void CProjectAgentImp::SetTemporarySupportByIndex(SupportIndexType tsIdx,const CTemporarySupportData& tsData)
{
   m_Check.TemporarySupport(tsIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set temporary support"));

   if ( *m_BridgeDescription.GetTemporarySupport(tsIdx) != tsData )
   {
      CBridgeLibraryEntryScope entries(*this);
      m_BridgeDescription.SetTemporarySupportByIndex(tsIdx,tsData);
      entries.UseAgain();
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetTemporarySupportByID(SupportIDType tsID,const CTemporarySupportData& tsData)
{
   m_Check.TemporarySupportID(tsID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set temporary support"));

   const CTemporarySupportData* pTS = m_BridgeDescription.FindTemporarySupport(tsID);
   SetTemporarySupportByIndex(pTS->GetIndex(),tsData);

   edit.Commit();
}

const CSplicedGirderData* CProjectAgentImp::GetGirder(const CGirderKey& girderKey) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   return pGroup->GetGirder(girderKey.girderIndex);
}

const CSplicedGirderData* CProjectAgentImp::FindGirder(GirderIDType gdrID) const
{
   return m_BridgeDescription.FindGirder(gdrID);
}

void CProjectAgentImp::SetGirder(const CGirderKey& girderKey,const CSplicedGirderData& girder)
{
   m_Check.Girder(girderKey);
   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   if (pGirder->GetSegmentCount() != girder.GetSegmentCount())
   {
      PGS_THROW_INPUT(InvalidValue, _T("The girder must have as many segments as the girder it replaces."), { {_T("segments"), girder.GetSegmentCount()} });
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder"));

   if ( *pGirder != girder )
   {
      // for girder spacing defined by there top width, there is a scenario where the top width of a single girder can
      // be changed by editing the girder alone (as opposed to editing all of the girders in a group at once).
      // if the top width of one girder is made different than the others, the top width grouping has to be adjusted
      //
      // determine if the top width changed
      pgsTypes::TopWidthType currentTopWidthType;
      std::array<Float64, 2> currentLeft, currentRight;
      pGirder->GetTopWidth(&currentTopWidthType, &currentLeft[pgsTypes::metStart], &currentRight[pgsTypes::metStart], &currentLeft[pgsTypes::metEnd], &currentRight[pgsTypes::metEnd]);

      pgsTypes::TopWidthType topWidthType;
      std::array<Float64, 2> Left, Right;
      girder.GetTopWidth(&topWidthType, &Left[pgsTypes::metStart], &Right[pgsTypes::metStart], &Left[pgsTypes::metEnd], &Right[pgsTypes::metEnd]);

      bool bTopWidthChanged = false;
      if (currentTopWidthType != topWidthType ||
         !IsEqual(currentLeft[pgsTypes::metStart], Left[pgsTypes::metStart]) ||
         !IsEqual(currentRight[pgsTypes::metStart], Right[pgsTypes::metStart]) ||
         !IsEqual(currentLeft[pgsTypes::metEnd], Left[pgsTypes::metEnd]) ||
         !IsEqual(currentRight[pgsTypes::metEnd], Right[pgsTypes::metEnd]))
      {
         bTopWidthChanged = true;
      }

      CBridgeLibraryEntryScope entries(*this);

      // do the copy
      // copy data only. Don't alter ID or Index
      pGirder->CopySplicedGirderData(&girder);

      entries.UseAgain();

      if (bTopWidthChanged && pGroup->GetGirderTopWidthGroupCount() <= 1)
      {
         // the top width of this girder changed and there isn't already groups.. make groups now
         pGroup->ExpandAllGirderTopWidthGroups();
      }

      Fire_GirderChanged(girderKey,0/*no hint*/);
   }

   edit.Commit();
}

const CPTData* CProjectAgentImp::GetPostTensioning(const CGirderKey& girderKey) const
{
   const CSplicedGirderData* pGirder = GetGirder(girderKey);
   return pGirder->GetPostTensioning();
}

void CProjectAgentImp::SetPostTensioning(const CGirderKey& girderKey,const CPTData& ptData)
{
   m_Check.Girder(girderKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set post tensioning"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   CPTData* pPTData = pGirder->GetPostTensioning();
   if ( *pPTData != ptData )
   {
      CBridgeLibraryEntryScope entries(*this);
      *pPTData = ptData;
      entries.UseAgain();
      Fire_GirderChanged(girderKey,GCH_POSTTENSIONING_CONFIGURATION);
   }

   edit.Commit();
}

const CPrecastSegmentData* CProjectAgentImp::GetPrecastSegmentData(const CSegmentKey& segmentKey) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   return pGirder->GetSegment(segmentKey.segmentIndex);
}

void CProjectAgentImp::SetPrecastSegmentData(const CSegmentKey& segmentKey,const CPrecastSegmentData& segment)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set precast segment data"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);

   if ( *pSegment != segment )
   {
      // copy only data. don't alter ID or Index
      CBridgeLibraryEntryScope entries(*this);

      pSegment->CopySegmentData(&segment,true);

      entries.UseAgain();


      Fire_GirderChanged(segmentKey,0/*no hint*/);
   }

   edit.Commit();
}

const CClosureJointData* CProjectAgentImp::GetClosureJointData(const CSegmentKey& closureKey) const
{
   const CGirderGroupData*   pGroup    = m_BridgeDescription.GetGirderGroup(closureKey.groupIndex);
   const CSplicedGirderData* pGirder   = pGroup->GetGirder(closureKey.girderIndex);
   const CPrecastSegmentData* pSegment = pGirder->GetSegment(closureKey.segmentIndex);
   return pSegment->GetClosureJoint(pgsTypes::metEnd);
}

void CProjectAgentImp::SetClosureJointData(const CSegmentKey& closureKey,const CClosureJointData& closure)
{
   m_Check.ClosureJoint(closureKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set closure joint data"));

   CGirderGroupData*    pGroup   = m_BridgeDescription.GetGirderGroup(closureKey.groupIndex);
   CSplicedGirderData*  pGirder  = pGroup->GetGirder(closureKey.girderIndex);
   CPrecastSegmentData* pSegment = pGirder->GetSegment(closureKey.segmentIndex);
   CClosureJointData*    pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);

   // this method sets the right closure joint data... there is not a closure
   // at the right end of the last segment
   ATLASSERT(pGirder->GetSegmentCount()-1 != closureKey.segmentIndex);

   if ( *pClosure != closure )
   {
      // copy only data. don't alter ID or Index
      pClosure->CopyClosureJointData(&closure);
      Fire_GirderChanged(closureKey,0/*no hint*/);
   }

   edit.Commit();
}

void CProjectAgentImp::SetSpanLength(SpanIndexType spanIdx,Float64 newLength)
{
   m_Check.Span(spanIdx);
   m_Check.Positive(newLength, _T("span length"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set span length"));

   if ( m_BridgeDescription.SetSpanLength(spanIdx,newLength) )
   {
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::MovePier(PierIndexType pierIdx,Float64 newStation,pgsTypes::MovePierOption moveOption)
{
   m_Check.Pier(pierIdx);
   m_Check.Number(newStation, _T("station"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Move pier"));

   if ( m_BridgeDescription.MovePier(pierIdx,newStation,moveOption) )
   {
      Fire_BridgeChanged();
   }

   edit.Commit();
}

SupportIndexType CProjectAgentImp::MoveTemporarySupport(SupportIndexType tsIdx,Float64 newStation)
{
   m_Check.TemporarySupport(tsIdx);
   m_Check.Number(newStation, _T("station"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Move temporary support"));

   SupportIndexType newIndex = m_BridgeDescription.MoveTemporarySupport(tsIdx,newStation);
   if ( newIndex != INVALID_INDEX )
   {
      Fire_BridgeChanged();
   }

   edit.Commit();
   return newIndex;
}

void CProjectAgentImp::SetMeasurementType(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,pgsTypes::MeasurementType mt)
{
   m_Check.Pier(pierIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set measurement type"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   CGirderSpacing2* pSpacing = pPier->GetGirderSpacing(pierFace);

   if ( pSpacing->GetMeasurementType() != mt )
   {
      pSpacing->SetMeasurementType(mt);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetMeasurementLocation(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,pgsTypes::MeasurementLocation ml)
{
   m_Check.Pier(pierIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set measurement location"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   CGirderSpacing2* pSpacing = pPier->GetGirderSpacing(pierFace);
   if ( pSpacing->GetMeasurementLocation() != ml )
   {
      pSpacing->SetMeasurementLocation(ml);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSlabOffset(Float64 slabOffset)
{
   m_Check.NotNegative(slabOffset, _T("slab offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset"));

   if ( m_BridgeDescription.GetSlabOffsetType() != pgsTypes::sotBridge ||
        !IsEqual(slabOffset,m_BridgeDescription.GetSlabOffset()) )
   {
      // slab offset type and/or value is chaning
      m_BridgeDescription.SetSlabOffsetType(pgsTypes::sotBridge);
      m_BridgeDescription.SetSlabOffset(slabOffset);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetWearingSurfaceType(pgsTypes::WearingSurfaceType wearingSurfaceType)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set wearing surface type"));

   if ( m_BridgeDescription.GetDeckDescription()->WearingSurface != wearingSurfaceType )
   {
      m_BridgeDescription.GetDeckDescription()->WearingSurface = wearingSurfaceType;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetHaunchInputDepthType(pgsTypes::HaunchInputDepthType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set haunch input depth type"));

   if (m_BridgeDescription.GetHaunchInputDepthType() != type)
   {
      m_BridgeDescription.SetHaunchInputDepthType(type);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::HaunchInputDepthType CProjectAgentImp::GetHaunchInputDepthType() const
{
   return m_BridgeDescription.GetHaunchInputDepthType();
}

void CProjectAgentImp::SetSlabOffsetType(pgsTypes::SlabOffsetType offsetType)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset type"));

   if ( m_BridgeDescription.GetSlabOffsetType() != offsetType )
   {
      m_BridgeDescription.SetSlabOffsetType(offsetType);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::SlabOffsetType CProjectAgentImp::GetSlabOffsetType() const
{
   return m_BridgeDescription.GetSlabOffsetType();
}

void CProjectAgentImp::SetSlabOffset(SupportIndexType supportIdx, pgsTypes::PierFaceType face, Float64 offset)
{
   m_Check.Pier(supportIdx);
   m_Check.NotNegative(offset, _T("slab offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset"));

      CPierData2* pPier = m_BridgeDescription.GetPier(supportIdx);
      if (m_BridgeDescription.GetSlabOffsetType() != pgsTypes::sotBearingLine || !IsEqual(pPier->GetSlabOffset(face), offset))
      {
         pPier->SetSlabOffset(face, offset);
         m_BridgeDescription.SetSlabOffsetType(pgsTypes::sotBearingLine);
         Fire_BridgeChanged();
      }

   edit.Commit();
}

void CProjectAgentImp::SetSlabOffset(SupportIndexType supportIdx, Float64 backSlabOffset,Float64 aheadSlabOffset)
{
   m_Check.Pier(supportIdx);
   m_Check.NotNegative(backSlabOffset, _T("back slab offset"));
   m_Check.NotNegative(aheadSlabOffset, _T("ahead slab offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset"));

      CPierData2* pPier = m_BridgeDescription.GetPier(supportIdx);
      if (m_BridgeDescription.GetSlabOffsetType() != pgsTypes::sotBearingLine || !IsEqual(pPier->GetSlabOffset(pgsTypes::Back), backSlabOffset) || !IsEqual(pPier->GetSlabOffset(pgsTypes::Ahead), aheadSlabOffset))
      {
         pPier->SetSlabOffset(backSlabOffset,aheadSlabOffset);
         m_BridgeDescription.SetSlabOffsetType(pgsTypes::sotBearingLine);
         Fire_BridgeChanged();
      }

   edit.Commit();
}

Float64 CProjectAgentImp::GetSlabOffset(SupportIndexType supportIdx, pgsTypes::PierFaceType face) const
{
      const CPierData2* pPier = m_BridgeDescription.GetPier(supportIdx);
      return pPier->GetSlabOffset(face);
}

void CProjectAgentImp::GetSlabOffset(SupportIndexType supportIdx, Float64* pBackSlabOffset, Float64* pAheadSlabOffset) const
{
      const CPierData2* pPier = m_BridgeDescription.GetPier(supportIdx);
      pPier->GetSlabOffset(pBackSlabOffset,pAheadSlabOffset);
}

void CProjectAgentImp::SetSlabOffset(const CSegmentKey& segmentKey, pgsTypes::MemberEndType end, Float64 offset)
{
   m_Check.Segment(segmentKey);
   m_Check.NotNegative(offset, _T("slab offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset"));

   CPrecastSegmentData* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   if (m_BridgeDescription.GetSlabOffsetType() != pgsTypes::sotSegment || !IsEqual(pSegment->GetSlabOffset(end), offset))
   {
      pSegment->SetSlabOffset(end, offset);
      m_BridgeDescription.SetSlabOffsetType(pgsTypes::sotSegment);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSlabOffset(const CSegmentKey& segmentKey, Float64 startSlabOffset, Float64 endSlabOffset)
{
   m_Check.Segment(segmentKey);
   m_Check.NotNegative(startSlabOffset, _T("start slab offset"));
   m_Check.NotNegative(endSlabOffset, _T("end slab offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set slab offset"));

   CPrecastSegmentData* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   if (m_BridgeDescription.GetSlabOffsetType() != pgsTypes::sotSegment || !IsEqual(pSegment->GetSlabOffset(pgsTypes::metStart), startSlabOffset) || !IsEqual(pSegment->GetSlabOffset(pgsTypes::metEnd), endSlabOffset))
   {
      pSegment->SetSlabOffset(startSlabOffset,endSlabOffset);
      m_BridgeDescription.SetSlabOffsetType(pgsTypes::sotSegment);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetSlabOffset(const CSegmentKey& segmentKey,pgsTypes::MemberEndType end) const
{
   CPrecastSegmentData* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   return pSegment->GetSlabOffset(end);
}

void CProjectAgentImp::GetSlabOffset(const CSegmentKey& segmentKey, Float64* pStartSlabOffset, Float64* pEndSlabOffset) const
{
   CPrecastSegmentData* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   pSegment->GetSlabOffset(pStartSlabOffset, pEndSlabOffset);
}

void CProjectAgentImp::SetFillet( Float64 Fillet)
{
   m_Check.NotNegative(Fillet, _T("fillet"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set fillet"));

   if ( !IsEqual(Fillet,m_BridgeDescription.GetFillet()) )
   {
      m_BridgeDescription.SetFillet(Fillet);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetFillet() const
{
   return m_BridgeDescription.GetFillet();
}

void CProjectAgentImp::SetAssumedExcessCamberType(pgsTypes::AssumedExcessCamberType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set assumed excess camber type"));

   if ( m_BridgeDescription.GetAssumedExcessCamberType() != type )
   {
      m_BridgeDescription.SetAssumedExcessCamberType(type);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::AssumedExcessCamberType CProjectAgentImp::GetAssumedExcessCamberType() const
{
   return m_BridgeDescription.GetAssumedExcessCamberType();
}

void CProjectAgentImp::SetAssumedExcessCamber( Float64 assumedExcessCamber)
{
   m_Check.Number(assumedExcessCamber, _T("assumed excess camber"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set assumed excess camber"));

   if ( m_BridgeDescription.GetAssumedExcessCamberType() != pgsTypes::aecBridge ||
        !IsEqual(assumedExcessCamber,m_BridgeDescription.GetAssumedExcessCamber()) )
   {
      // AssumedExcessCamber type and/or value is changing
      m_BridgeDescription.SetAssumedExcessCamberType(pgsTypes::aecBridge);
      m_BridgeDescription.SetAssumedExcessCamber(assumedExcessCamber);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetAssumedExcessCamber(SpanIndexType spanIdx, Float64 assumedExcessCamber)
{
   m_Check.Span(spanIdx);
   m_Check.Number(assumedExcessCamber, _T("assumed excess camber"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set assumed excess camber"));

   CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   if ( m_BridgeDescription.GetAssumedExcessCamberType() != pgsTypes::aecSpan || 
        !IsEqual(pSpan->GetAssumedExcessCamber(0), assumedExcessCamber) )
   {
      m_BridgeDescription.SetAssumedExcessCamberType(pgsTypes::aecSpan);
      pSpan->SetAssumedExcessCamber(assumedExcessCamber);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetAssumedExcessCamber( SpanIndexType spanIdx, GirderIndexType gdrIdx, Float64 assumedExcessCamber)
{
   m_Check.GirderInSpan(spanIdx, gdrIdx);
   m_Check.Number(assumedExcessCamber, _T("assumed excess camber"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set assumed excess camber"));

   CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   if ( m_BridgeDescription.GetAssumedExcessCamberType() != pgsTypes::aecGirder ||
       !IsEqual(pSpan->GetAssumedExcessCamber(gdrIdx), assumedExcessCamber) )
   {
      m_BridgeDescription.SetAssumedExcessCamberType(pgsTypes::aecGirder);
      pSpan->SetAssumedExcessCamber(gdrIdx, assumedExcessCamber);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAssumedExcessCamber( SpanIndexType spanIdx, GirderIndexType gdrIdx) const
{
   const CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   return pSpan->GetAssumedExcessCamber(gdrIdx);
}

void CProjectAgentImp::SetHaunchInputLocationType(pgsTypes::HaunchInputLocationType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set haunch input location type"));

   if (m_BridgeDescription.GetHaunchInputLocationType() != type)
   {
      m_BridgeDescription.SetHaunchInputLocationType(type);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::HaunchInputLocationType CProjectAgentImp::GetHaunchInputLocationType() const
{
   return m_BridgeDescription.GetHaunchInputLocationType();
}

void CProjectAgentImp::SetHaunchLayoutType(pgsTypes::HaunchLayoutType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set haunch layout type"));

   if (m_BridgeDescription.GetHaunchLayoutType() != type)
   {
      m_BridgeDescription.SetHaunchLayoutType(type);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::HaunchLayoutType CProjectAgentImp::GetHaunchLayoutType() const
{
   return m_BridgeDescription.GetHaunchLayoutType();
}

void CProjectAgentImp::SetHaunchInputDistributionType(pgsTypes::HaunchInputDistributionType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set haunch input distribution type"));

   if (m_BridgeDescription.GetHaunchInputDistributionType() != type)
   {
      m_BridgeDescription.SetHaunchInputDistributionType(type);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::HaunchInputDistributionType CProjectAgentImp::GetHaunchInputDistributionType() const
{
   return m_BridgeDescription.GetHaunchInputDistributionType();
}

void CProjectAgentImp::SetDirectHaunchDepths4Bridge(const std::vector<Float64>& haunchDepths)
{
   for (const auto depth : haunchDepths) m_Check.NotNegative(depth, _T("haunch depth"));
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
   if (pgsTypes::hidACamber==haunchInputDepthType || pgsTypes::hilSame4Bridge!=haunchInputLocationType || haunchDepths.size()!=haunchInputDistributionType)
   {
      PGS_THROW_INPUT(InvalidValue, _T("The haunch depths can't be set this way, because the haunch input settings of the bridge are for another way."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set direct haunch depths"));

   m_BridgeDescription.SetDirectHaunchDepths(haunchDepths);
   Fire_BridgeChanged();


   edit.Commit();
}

void CProjectAgentImp::SetDirectHaunchDepthsPerSpan(SpanIndexType spanIdx,const std::vector<Float64>& haunchDepths)
{
   m_Check.Span(spanIdx);
   for (const auto depth : haunchDepths) m_Check.NotNegative(depth, _T("haunch depth"));
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
   if (pgsTypes::hidACamber==haunchInputDepthType || pgsTypes::hilSame4AllGirders!=haunchInputLocationType || haunchLayoutType!=pgsTypes::hltAlongSpans || haunchDepths.size()!=haunchInputDistributionType )
   {
      PGS_THROW_INPUT(InvalidValue, _T("The haunch depths can't be set this way, because the haunch input settings of the bridge are for another way."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set direct haunch depths per span"));

   CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   pSpan->SetDirectHaunchDepths(haunchDepths);
   Fire_BridgeChanged();


   edit.Commit();
}

void CProjectAgentImp::SetDirectHaunchDepthsPerSpan(SpanIndexType spanIdx,GirderIndexType gdrIdx,const std::vector<Float64>& haunchDepths)
{
   m_Check.GirderInSpan(spanIdx, gdrIdx);
   for (const auto depth : haunchDepths) m_Check.NotNegative(depth, _T("haunch depth"));
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
   if (pgsTypes::hidACamber==haunchInputDepthType || pgsTypes::hilPerEach!=haunchInputLocationType || haunchLayoutType!=pgsTypes::hltAlongSpans || haunchDepths.size()!=haunchInputDistributionType)
   {
      PGS_THROW_INPUT(InvalidValue, _T("The haunch depths can't be set this way, because the haunch input settings of the bridge are for another way."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set direct haunch depths per span"));

   CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   pSpan->SetDirectHaunchDepths(gdrIdx, haunchDepths);
   Fire_BridgeChanged();


   edit.Commit();
}

void CProjectAgentImp::SetDirectHaunchDepthsPerSegment(GroupIndexType group,SegmentIndexType segmentIdx,const std::vector<Float64>& haunchDepths)
{
   m_Check.Segment(CSegmentKey(group, 0, segmentIdx));
   for (const auto depth : haunchDepths) m_Check.NotNegative(depth, _T("haunch depth"));
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
   if (pgsTypes::hidACamber==haunchInputDepthType || pgsTypes::hilPerEach!=haunchInputLocationType || haunchLayoutType!=pgsTypes::hltAlongSegments || haunchDepths.size()!=haunchInputDistributionType)
   {
      PGS_THROW_INPUT(InvalidValue, _T("The haunch depths can't be set this way, because the haunch input settings of the bridge are for another way."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set direct haunch depths per segment"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(group);
   GirderIndexType nGdrs = pGroup->GetGirderCount();
   for (GirderIndexType iGdr = 0; iGdr < nGdrs; iGdr++)
   {
      pGroup->GetGirder(iGdr)->GetSegment(segmentIdx)->SetDirectHaunchDepths(haunchDepths);
      Fire_BridgeChanged();
   }


   edit.Commit();
}

void CProjectAgentImp::SetDirectHaunchDepthsPerSegment(GroupIndexType group,GirderIndexType gdrIdx,SegmentIndexType segmentIdx,const std::vector<Float64>& haunchDepths)
{
   m_Check.Segment(CSegmentKey(group, gdrIdx, segmentIdx));
   for (const auto depth : haunchDepths) m_Check.NotNegative(depth, _T("haunch depth"));
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
   if (pgsTypes::hidACamber==haunchInputDepthType || pgsTypes::hilPerEach!=haunchInputLocationType || haunchLayoutType!=pgsTypes::hltAlongSegments || haunchDepths.size()!=haunchInputDistributionType)
   {
      PGS_THROW_INPUT(InvalidValue, _T("The haunch depths can't be set this way, because the haunch input settings of the bridge are for another way."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set direct haunch depths per segment"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(group);
   pGroup->GetGirder(gdrIdx)->GetSegment(segmentIdx)->SetDirectHaunchDepths(haunchDepths);
   Fire_BridgeChanged();


   edit.Commit();
}

std::vector<Float64> CProjectAgentImp::GetDirectHaunchDepthsPerSpan(SpanIndexType spanIdx,GirderIndexType gdrIdx)
{
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   if (pgsTypes::hidACamber == haunchInputDepthType || haunchLayoutType != pgsTypes::hltAlongSpans)
   {
      ATLASSERT(0); // setting(s) are wrong above. Do nothing
      pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
      return std::vector<Float64>(haunchInputDistributionType,0.0);
   }
   else
   {
      CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
      return pSpan->GetDirectHaunchDepths(gdrIdx);
   }
}

std::vector<Float64> CProjectAgentImp::GetDirectHaunchDepthsPerSegment(GroupIndexType group,GirderIndexType gdrIdx,SegmentIndexType segmentIdx)
{
   pgsTypes::HaunchInputDepthType haunchInputDepthType = m_BridgeDescription.GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = m_BridgeDescription.GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = m_BridgeDescription.GetHaunchLayoutType();
   if (pgsTypes::hidACamber == haunchInputDepthType || haunchLayoutType != pgsTypes::hltAlongSegments)
   {
      ATLASSERT(0); // setting(s) are wrong above. Do nothing
      pgsTypes::HaunchInputDistributionType haunchInputDistributionType = m_BridgeDescription.GetHaunchInputDistributionType();
      return std::vector<Float64>(haunchInputDistributionType,0.0);
   }
   else
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(group);
      return pGroup->GetGirder(gdrIdx)->GetSegment(segmentIdx)->GetDirectHaunchDepths();
   }
}

std::pair<bool,CBridgeDescription2> CProjectAgentImp::ConvertHaunchToSlabOffsetInput(const CBridgeDescription2& bridgeDesc, pgsTypes::SlabOffsetType newSlabOffsetType) const
{
   HaunchDepthInputConversionTool tool(&bridgeDesc, m_pBroker, false);
   return tool.ConvertToSlabOffsetInput(newSlabOffsetType);
}

std::pair<bool,CBridgeDescription2> CProjectAgentImp::ConvertHaunchToDirectHaunchInput(const CBridgeDescription2& bridgeDesc, pgsTypes::HaunchInputLocationType newHaunchInputLocationType, pgsTypes::HaunchLayoutType newHaunchLayoutType, pgsTypes::HaunchInputDistributionType newHaunchInputDistributionType, bool forceInit) const
{
   HaunchDepthInputConversionTool tool(&bridgeDesc, m_pBroker, false);
   return tool.ConvertToDirectHaunchInput(newHaunchInputLocationType, newHaunchLayoutType, newHaunchInputDistributionType, forceInit);
}

std::pair<bool,CBridgeDescription2> CProjectAgentImp::DesignHaunches(const CBridgeDescription2& bridgeDesc, const CGirderKey& rDesignGirderKey, GirderIndexType sourceGirderIdx, pgsTypes::HaunchInputDistributionType inputDistributionType, bool bApply2AllGdrs) const
{
   HaunchDepthInputConversionTool tool(&bridgeDesc, m_pBroker, false);
   return tool.DesignHaunches(rDesignGirderKey, sourceGirderIdx, inputDistributionType, bApply2AllGdrs);
}

std::vector<pgsTypes::BoundaryConditionType> CProjectAgentImp::GetBoundaryConditionTypes(PierIndexType pierIdx) const
{
   return m_BridgeDescription.GetBoundaryConditionTypes(pierIdx);
}

std::vector<pgsTypes::PierSegmentConnectionType> CProjectAgentImp::GetPierSegmentConnectionTypes(PierIndexType pierIdx) const
{
   return m_BridgeDescription.GetPierSegmentConnectionTypes(pierIdx);
}

const CTimelineManager* CProjectAgentImp::GetTimelineManager() const
{
   return m_BridgeDescription.GetTimelineManager();
}

void CProjectAgentImp::SetTimelineManager(const CTimelineManager& timelineMgr)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set timeline manager"));

   if (*m_BridgeDescription.GetTimelineManager() != timelineMgr)
   {
      m_BridgeDescription.SetTimelineManager(&timelineMgr);

      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::AddTimelineEvent(const CTimelineEvent& timelineEvent)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Add timeline event"));

   EventIndexType idx;
   m_Check.TimelineResult(m_BridgeDescription.GetTimelineManager()->AddTimelineEvent(timelineEvent,true,&idx));

   Fire_BridgeChanged();

   edit.Commit();
   return idx;
}

EventIndexType CProjectAgentImp::GetEventCount() const
{
   return m_BridgeDescription.GetTimelineManager()->GetEventCount();
}

const CTimelineEvent* CProjectAgentImp::GetEventByIndex(EventIndexType eventIdx) const
{
   return m_BridgeDescription.GetTimelineManager()->GetEventByIndex(eventIdx);
}

const CTimelineEvent* CProjectAgentImp::GetEventByID(EventIDType eventID) const
{
   return m_BridgeDescription.GetTimelineManager()->GetEventByID(eventID);
}

void CProjectAgentImp::SetEventByIndex(EventIndexType eventIdx,const CTimelineEvent& timelineEvent)
{
   m_Check.Event(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set event"));

   const CTimelineEvent* pTimelineEvent = m_BridgeDescription.GetTimelineManager()->GetEventByIndex(eventIdx);
   if ( *pTimelineEvent != timelineEvent )
   {
      m_Check.TimelineResult(m_BridgeDescription.GetTimelineManager()->SetEventByIndex(eventIdx,timelineEvent,true));
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetEventByID(EventIDType eventID,const CTimelineEvent& timelineEvent)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set event"));

   const CTimelineEvent* pTimelineEvent = m_BridgeDescription.GetTimelineManager()->GetEventByID(eventID);
   if ( *pTimelineEvent != timelineEvent )
   {
      m_Check.TimelineResult(m_BridgeDescription.GetTimelineManager()->SetEventByID(eventID,timelineEvent,true));
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSegmentConstructionEventByIndex(const CSegmentKey& segmentKey,EventIndexType eventIdx)
{
   m_Check.Segment(segmentKey);
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment construction event"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventIndex(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentConstructionEventByIndex(segmentID,eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSegmentConstructionEventByID(const CSegmentKey& segmentKey,EventIDType eventID)
{
   m_Check.Segment(segmentKey);
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment construction event"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventID(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentConstructionEventByID(segmentID,eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetSegmentConstructionEventIndex(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();
   return m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventIndex(segmentID);
}

EventIDType CProjectAgentImp::GetSegmentConstructionEventID(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();
   return m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventID(segmentID);
}

EventIndexType CProjectAgentImp::GetPierErectionEvent(PierIndexType pierIdx) const
{
   const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   PierIDType pierID = pPier->GetID();
   return m_BridgeDescription.GetTimelineManager()->GetPierErectionEventIndex(pierID);
}

void CProjectAgentImp::SetPierErectionEventByIndex(PierIndexType pierIdx,EventIndexType eventIdx)
{
   m_Check.Pier(pierIdx);
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set pier erection event"));

   const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   PierIDType pierID = pPier->GetID();

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetPierErectionEventIndex(pierID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetPierErectionEventByIndex(pierID,eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetPierErectionEventByID(PierIndexType pierIdx,EventIDType eventID)
{
   m_Check.Pier(pierIdx);
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set pier erection event"));

   const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   PierIDType pierID = pPier->GetID();

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetPierErectionEventID(pierID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetPierErectionEventByID(pierID,eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetTempSupportEventsByIndex(SupportIndexType tsIdx,EventIndexType erectIdx,EventIndexType removeIdx)
{
   m_Check.TemporarySupport(tsIdx);
   m_Check.EventOrNone(erectIdx);
   m_Check.EventOrNone(removeIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set temp support events"));

   const CTemporarySupportData* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   SupportIDType tsID = pTS->GetID();

   SetTempSupportEventsByID(tsID,erectIdx,removeIdx);

   edit.Commit();
}

void CProjectAgentImp::SetTempSupportEventsByID(SupportIDType tsID,EventIndexType erectIdx,EventIndexType removeIdx)
{
   m_Check.TemporarySupportID(tsID);
   m_Check.EventOrNone(erectIdx);
   m_Check.EventOrNone(removeIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set temp support events"));

   EventIndexType currErectEventIdx, currRemoveEventIdx;
   m_BridgeDescription.GetTimelineManager()->GetTempSupportEvents(tsID,&currErectEventIdx,&currRemoveEventIdx);
   if ( erectIdx != currErectEventIdx || removeIdx != currRemoveEventIdx )
   {
      m_BridgeDescription.GetTimelineManager()->SetTempSupportEvents(tsID,erectIdx,removeIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSegmentErectionEventByIndex(const CSegmentKey& segmentKey,EventIndexType eventIdx)
{
   m_Check.Segment(segmentKey);
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment erection event"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventIndex(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentErectionEventByIndex(segmentID,eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSegmentErectionEventByID(const CSegmentKey& segmentKey,EventIDType eventID)
{
   m_Check.Segment(segmentKey);
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment erection event"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventID(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentErectionEventByID(segmentID,eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetSegmentErectionEventIndex(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   return m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventIndex(segmentID);
}

EventIDType CProjectAgentImp::GetSegmentErectionEventID(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   return m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventID(segmentID);
}

void CProjectAgentImp::SetSegmentEventsByIndex(const CSegmentKey& segmentKey,EventIndexType constructionEventIdx,EventIndexType erectionEventIdx)
{
   m_Check.Segment(segmentKey);
   m_Check.EventOrNone(constructionEventIdx);
   m_Check.EventOrNone(erectionEventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment events"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( constructionEventIdx != m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventIndex(segmentID) ||
        erectionEventIdx     != m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventIndex(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentEvents(segmentID,constructionEventIdx,erectionEventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetSegmentEventsByID(const CSegmentKey& segmentKey,EventIDType constructionEventID,EventIDType erectionEventID)
{
   m_Check.Segment(segmentKey);
   m_Check.EventID(constructionEventID);
   m_Check.EventID(erectionEventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment events"));

   const CPrecastSegmentData* pSegment = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex)->GetGirder(segmentKey.girderIndex)->GetSegment(segmentKey.segmentIndex);
   SegmentIDType segmentID = pSegment->GetID();

   if ( constructionEventID != m_BridgeDescription.GetTimelineManager()->GetSegmentConstructionEventID(segmentID) ||
        erectionEventID     != m_BridgeDescription.GetTimelineManager()->GetSegmentErectionEventID(segmentID) )
   {
      m_BridgeDescription.GetTimelineManager()->SetSegmentConstructionEventByID(segmentID,constructionEventID);
      m_BridgeDescription.GetTimelineManager()->SetSegmentErectionEventByID(segmentID,erectionEventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::GetSegmentEventsByIndex(const CSegmentKey& segmentKey,EventIndexType* constructionEventIdx,EventIndexType* erectionEventIdx) const
{
   *constructionEventIdx = GetSegmentConstructionEventIndex(segmentKey);
   *erectionEventIdx     = GetSegmentErectionEventIndex(segmentKey);
}

void CProjectAgentImp::GetSegmentEventsByID(const CSegmentKey& segmentKey,EventIDType* constructionEventID,EventIDType* erectionEventID) const
{
   *constructionEventID = GetSegmentConstructionEventID(segmentKey);
   *erectionEventID     = GetSegmentErectionEventID(segmentKey);
}

EventIndexType CProjectAgentImp::GetCastClosureJointEventIndex(GroupIndexType grpIdx,IndexType closureIdx) const
{
   const CClosureJointData* pClosure = m_BridgeDescription.GetGirderGroup(grpIdx)->GetGirder(0)->GetClosureJoint(closureIdx);
   return m_BridgeDescription.GetTimelineManager()->GetCastClosureJointEventIndex(pClosure);
}

EventIDType CProjectAgentImp::GetCastClosureJointEventID(GroupIndexType grpIdx,IndexType closureIdx) const
{
   const CClosureJointData* pClosure = m_BridgeDescription.GetGirderGroup(grpIdx)->GetGirder(0)->GetClosureJoint(closureIdx);
   return m_BridgeDescription.GetTimelineManager()->GetCastClosureJointEventID(pClosure);
}

void CProjectAgentImp::SetCastClosureJointEventByIndex(GroupIndexType grpIdx,IndexType closureIdx,EventIndexType eventIdx)
{
   m_Check.ClosureJoint(grpIdx, closureIdx);
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast closure joint event"));

   const CClosureJointData* pClosure = m_BridgeDescription.GetGirderGroup(grpIdx)->GetGirder(0)->GetClosureJoint(closureIdx);
   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetCastClosureJointEventIndex(pClosure) )
   {
      m_BridgeDescription.GetTimelineManager()->SetCastClosureJointEventByIndex(pClosure,eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetCastClosureJointEventByID(GroupIndexType grpIdx,IndexType closureIdx,IDType eventID)
{
   m_Check.ClosureJoint(grpIdx, closureIdx);
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast closure joint event"));

   const CClosureJointData* pClosure = m_BridgeDescription.GetGirderGroup(grpIdx)->GetGirder(0)->GetClosureJoint(closureIdx);
   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetCastClosureJointEventID(pClosure) )
   {
      m_BridgeDescription.GetTimelineManager()->SetCastClosureJointEventByID(pClosure,eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetStressTendonEventIndex(const CGirderKey& girderKey,DuctIndexType ductIdx) const
{
   ASSERT_GIRDER_KEY(girderKey);
   GirderIDType girderID = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex)->GetID();
   return m_BridgeDescription.GetTimelineManager()->GetStressTendonEventIndex(girderID,ductIdx);
}

EventIDType CProjectAgentImp::GetStressTendonEventID(const CGirderKey& girderKey,DuctIndexType ductIdx) const
{
   ASSERT_GIRDER_KEY(girderKey);
   GirderIDType girderID = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex)->GetID();
   return m_BridgeDescription.GetTimelineManager()->GetStressTendonEventID(girderID,ductIdx);
}

void CProjectAgentImp::SetStressTendonEventByIndex(const CGirderKey& girderKey,DuctIndexType ductIdx,EventIndexType eventIdx)
{
   m_Check.Duct(girderKey, ductIdx);
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set stress tendon event"));

   GirderIDType girderID = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex)->GetID();
   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetStressTendonEventIndex(girderID,ductIdx) )
   {
      m_BridgeDescription.GetTimelineManager()->SetStressTendonEventByIndex(girderID,ductIdx,eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetStressTendonEventByID(const CGirderKey& girderKey,DuctIndexType ductIdx,EventIDType eventID)
{
   m_Check.Duct(girderKey, ductIdx);
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set stress tendon event"));

   GirderIDType girderID = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex)->GetID();
   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetStressTendonEventID(girderID,ductIdx) )
   {
      m_BridgeDescription.GetTimelineManager()->SetStressTendonEventByID(girderID,ductIdx,eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetCastLongitudinalJointEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetCastLongitudinalJointEventIndex();
}

EventIDType CProjectAgentImp::GetCastLongitudinalJointEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetCastLongitudinalJointEventID();
}

int CProjectAgentImp::SetCastLongitudinalJointEventByIndex(EventIndexType eventIdx, bool bAdjustTimeline)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast longitudinal joint event"));

   int result = TLM_SUCCESS;
   if (eventIdx != m_BridgeDescription.GetTimelineManager()->GetCastLongitudinalJointEventIndex())
   {
      result = m_BridgeDescription.GetTimelineManager()->SetCastLongitudinalJointEventByIndex(eventIdx, bAdjustTimeline);
      if (result == TLM_SUCCESS)
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
   return result;
}

int CProjectAgentImp::SetCastLongitudinalJointEventByID(EventIDType eventID, bool bAdjustTimeline)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast longitudinal joint event"));

   int result = TLM_SUCCESS;
   if (eventID != m_BridgeDescription.GetTimelineManager()->GetCastLongitudinalJointEventID())
   {
      result = m_BridgeDescription.GetTimelineManager()->SetCastLongitudinalJointEventByID(eventID, bAdjustTimeline);
      if (result == TLM_SUCCESS)
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
   return result;
}

EventIndexType CProjectAgentImp::GetCastDeckEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetCastDeckEventIndex();
}

EventIDType CProjectAgentImp::GetCastDeckEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetCastDeckEventID();
}

int CProjectAgentImp::SetCastDeckEventByIndex(EventIndexType eventIdx,bool bAdjustTimeline)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast deck event"));

   int result = TLM_SUCCESS;
   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetCastDeckEventIndex() )
   {
      result = m_BridgeDescription.GetTimelineManager()->SetCastDeckEventByIndex(eventIdx,bAdjustTimeline);
      if ( result == TLM_SUCCESS )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
   return result;
}

int CProjectAgentImp::SetCastDeckEventByID(EventIDType eventID,bool bAdjustTimeline)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set cast deck event"));

   int result = TLM_SUCCESS;
   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetCastDeckEventID() )
   {
      result = m_BridgeDescription.GetTimelineManager()->SetCastDeckEventByID(eventID,bAdjustTimeline);
      if ( result == TLM_SUCCESS )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
   return result;
}

EventIndexType CProjectAgentImp::GetIntermediateDiaphragmsLoadEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetIntermediateDiaphragmsLoadEventIndex();
}

EventIDType CProjectAgentImp::GetIntermediateDiaphragmsLoadEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetIntermediateDiaphragmsLoadEventID();
}

void CProjectAgentImp::SetIntermediateDiaphragmsLoadEventByIndex(EventIndexType eventIdx)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set intermediate diaphragms load event"));

   if (eventIdx != m_BridgeDescription.GetTimelineManager()->GetIntermediateDiaphragmsLoadEventIndex())
   {
      m_BridgeDescription.GetTimelineManager()->SetIntermediateDiaphragmsLoadEventByIndex(eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetIntermediateDiaphragmsLoadEventByID(EventIDType eventID)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set intermediate diaphragms load event"));

   if (eventID != m_BridgeDescription.GetTimelineManager()->GetIntermediateDiaphragmsLoadEventID())
   {
      m_BridgeDescription.GetTimelineManager()->SetIntermediateDiaphragmsLoadEventByID(eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetRailingSystemLoadEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetRailingSystemLoadEventIndex();
}

EventIDType CProjectAgentImp::GetRailingSystemLoadEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetRailingSystemLoadEventID();
}

void CProjectAgentImp::SetRailingSystemLoadEventByIndex(EventIndexType eventIdx)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set railing system load event"));

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetRailingSystemLoadEventIndex() )
   {
      m_BridgeDescription.GetTimelineManager()->SetRailingSystemLoadEventByIndex(eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetRailingSystemLoadEventByID(EventIDType eventID)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set railing system load event"));

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetRailingSystemLoadEventID() )
   {
      m_BridgeDescription.GetTimelineManager()->SetRailingSystemLoadEventByID(eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetOverlayLoadEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetOverlayLoadEventIndex();
}

EventIDType CProjectAgentImp::GetOverlayLoadEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetOverlayLoadEventID();
}

void CProjectAgentImp::SetOverlayLoadEventByIndex(EventIndexType eventIdx)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set overlay load event"));

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetOverlayLoadEventIndex() )
   {
      m_BridgeDescription.GetTimelineManager()->SetOverlayLoadEventByIndex(eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetOverlayLoadEventByID(EventIDType eventID)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set overlay load event"));

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetOverlayLoadEventID() )
   {
      m_BridgeDescription.GetTimelineManager()->SetOverlayLoadEventByID(eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

EventIndexType CProjectAgentImp::GetLiveLoadEventIndex() const
{
   return m_BridgeDescription.GetTimelineManager()->GetLiveLoadEventIndex();
}

EventIDType CProjectAgentImp::GetLiveLoadEventID() const
{
   return m_BridgeDescription.GetTimelineManager()->GetLiveLoadEventID();
}

void CProjectAgentImp::SetLiveLoadEventByIndex(EventIndexType eventIdx)
{
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set live load event"));

   if ( eventIdx != m_BridgeDescription.GetTimelineManager()->GetLiveLoadEventIndex() )
   {
      m_BridgeDescription.GetTimelineManager()->SetLiveLoadEventByIndex(eventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetLiveLoadEventByID(EventIDType eventID)
{
   m_Check.EventID(eventID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set live load event"));

   if ( eventID != m_BridgeDescription.GetTimelineManager()->GetLiveLoadEventID() )
   {
      m_BridgeDescription.GetTimelineManager()->SetLiveLoadEventByID(eventID);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

GroupIDType CProjectAgentImp::GetGroupID(GroupIndexType groupIdx) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(groupIdx);
   if ( pGroup == nullptr )
   {
      return INVALID_ID;
   }

   return pGroup->GetID();
}

GirderIDType CProjectAgentImp::GetGirderID(const CGirderKey& girderKey) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   if ( pGroup == nullptr )
   {
      return INVALID_ID;
   }

   const CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   if ( pGirder == nullptr )
   {
      return INVALID_ID;
   }

   return pGirder->GetID();
}

SegmentIDType CProjectAgentImp::GetSegmentID(const CSegmentKey& segmentKey) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   if ( pGroup == nullptr )
   {
      return INVALID_ID;
   }

   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   if ( pGirder == nullptr )
   {
      return INVALID_ID;
   }

   const CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);
   if (pSegment == nullptr )
   {
      return INVALID_ID;
   }

   return pSegment->GetID();
}

void CProjectAgentImp::SetBearingType(pgsTypes::BearingType offsetType)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bearing type"));

   if (offsetType != GetBearingType())
   {
      m_BridgeDescription.SetBearingType(offsetType);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::BearingType CProjectAgentImp::GetBearingType() const
{
   return m_BridgeDescription.GetBearingType();
}

void CProjectAgentImp::SetBearingData(const CBearingData2* pBearingData)
{
   PRECONDITION_NOT_NULL(pBearingData);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bearing data"));

   if ( m_BridgeDescription.GetBearingType() != pgsTypes::brtBridge ||
        *pBearingData != *m_BridgeDescription.GetBearingData() )
   {
      m_BridgeDescription.SetBearingType(pgsTypes::brtBridge);
      m_BridgeDescription.SetBearingData(*pBearingData);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBearingData(GroupIndexType grpIdx, PierIndexType pierIdx, pgsTypes::PierFaceType face, const CBearingData2* pBearingData)
{
   m_Check.Pier(pierIdx);
   PRECONDITION_NOT_NULL(pBearingData);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bearing data"));

   if ( m_BridgeDescription.GetBearingType() != pgsTypes::brtPier ||
        *pBearingData != *m_BridgeDescription.GetPier(pierIdx)->GetBearingData(0,face))
   {
      m_BridgeDescription.SetBearingType(pgsTypes::brtPier);
      m_BridgeDescription.GetPier(pierIdx)->SetBearingData(0,face,*pBearingData);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBearingData(GroupIndexType grpIdx, PierIndexType pierIdx, pgsTypes::PierFaceType face, GirderIndexType gdrIdx, const CBearingData2* pBearingData)
{
   m_Check.GirderAtPier(pierIdx, face, gdrIdx);
   PRECONDITION_NOT_NULL(pBearingData);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set bearing data"));

   if ( m_BridgeDescription.GetBearingType() != pgsTypes::brtGirder ||
        *pBearingData != *m_BridgeDescription.GetPier(pierIdx)->GetBearingData(gdrIdx,face))
   {
      m_BridgeDescription.SetBearingType(pgsTypes::brtGirder);
      m_BridgeDescription.GetPier(pierIdx)->SetBearingData(gdrIdx,face,*pBearingData);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

const CBearingData2* CProjectAgentImp::GetBearingData(PierIDType pierIdx, pgsTypes::PierFaceType face, GirderIndexType gdrIdx) const
{
   if (m_BridgeDescription.GetBearingType() == pgsTypes::brtBridge)
   {
      return m_BridgeDescription.GetBearingData();
   }
   else
   {
      GirderIndexType gdr = m_BridgeDescription.GetBearingType() == pgsTypes::brtGirder ? gdrIdx : 0;

      const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
      return pPier->GetBearingData(gdr,face);
   }
}

void CProjectAgentImp::SetConnectionGeometry(PierIndexType pierIdx, pgsTypes::PierFaceType face,
                                             Float64 endDist, ConnectionLibraryEntry::EndDistanceMeasurementType endDistMeasure,
                                             Float64 bearingOffset, ConnectionLibraryEntry::BearingOffsetMeasurementType bearingOffsetMeasurementType)
{
   m_Check.Pier(pierIdx);
   m_Check.Number(endDist, _T("end distance"));
   m_Check.Number(bearingOffset, _T("bearing offset"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set connection geometry"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   bool wasSet = false;
   wasSet |= pPier->SetGirderEndDistance(face, endDist, endDistMeasure);
   wasSet |= pPier->SetBearingOffset(face, bearingOffset, bearingOffsetMeasurementType);

   if (wasSet)
   {
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::GetConnectionGeometry(PierIndexType pierIdx, pgsTypes::PierFaceType face,
                                             Float64* endDist, ConnectionLibraryEntry::EndDistanceMeasurementType* endDistMeasure,
                                             Float64* bearingOffset, ConnectionLibraryEntry::BearingOffsetMeasurementType* bearingOffsetMeasure) const
{
   const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   std::tie(*endDist,*endDistMeasure) = pPier->GetGirderEndDistance(face, true);
   std::tie(*bearingOffset,*bearingOffsetMeasure) = pPier->GetBearingOffset(face, true);
}

void CProjectAgentImp::GetPierDiaphragmData(PierIndexType pierIdx, pgsTypes::PierFaceType face,
                                    Float64* pHeight, Float64* pWidth, ConnectionLibraryEntry::DiaphragmLoadType* pLoadType, Float64* pLoadLocation) const
{
   const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   *pHeight = pPier->GetDiaphragmHeight(face);
   *pWidth = pPier->GetDiaphragmWidth(face);
   *pLoadType = pPier->GetDiaphragmLoadType(face);
   *pLoadLocation = pPier->GetDiaphragmLoadLocation(face);
}

bool CProjectAgentImp::IsCompatibleGirder(const CGirderKey& girderKey, LPCTSTR lpszGirderName) const
{
   ASSERT_GIRDER_KEY(girderKey);
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   std::vector<std::_tstring> vGirderNames;
   GirderIndexType nGirders = pGroup->GetGirderCount();
   for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
   {
      const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
      vGirderNames.push_back(pGirder->GetGirderName());
   }
   vGirderNames[girderKey.girderIndex] = lpszGirderName;
   return AreGirdersCompatible(vGirderNames);
}

bool CProjectAgentImp::AreGirdersCompatible(GroupIndexType groupIdx) const
{
   GroupIndexType firstGrpIdx = (groupIdx == ALL_GROUPS ? 0 : groupIdx);
   GroupIndexType lastGrpIdx = (groupIdx == ALL_GROUPS ? m_BridgeDescription.GetGirderGroupCount() - 1 : groupIdx);
   for (GroupIndexType grpIdx = firstGrpIdx; grpIdx <= lastGrpIdx; grpIdx++)
   {
      const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);

      std::vector<std::_tstring> vGirderNames;
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
      {
         const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         vGirderNames.push_back(pGirder->GetGirderName());
      }
      
      if (!AreGirdersCompatible(vGirderNames))
      {
         return false;
      }
   }
   return true;
}

bool CProjectAgentImp::AreGirdersCompatible(const std::vector<std::_tstring>& vGirderNames) const
{
   return AreGirdersCompatible(m_BridgeDescription, vGirderNames);
}

bool CProjectAgentImp::AreGirdersCompatible(const CBridgeDescription2& bridgeDescription,const std::vector<std::_tstring>& vGirderNames) const
{
   pgsTypes::SupportedDeckType deckType = bridgeDescription.GetDeckDescription()->GetDeckType();
   pgsTypes::SupportedBeamSpacing spacingType = bridgeDescription.GetGirderSpacingType();
   if (spacingType != pgsTypes::sbsConstantAdjacent)
   {
      // compatibilty check only applies to constant adjacent spacing
      return true;
   }

   const GirderLibraryEntry* pGirderEntry = GetGirderEntry(vGirderNames.front().c_str());
   auto factory = pGirderEntry->GetBeamFactory();
   const auto& dimensions = pGirderEntry->GetDimensions();
   Float64 Smin, Smax;
   factory->GetAllowableSpacingRange(dimensions, deckType, spacingType, &Smin, &Smax);

   auto iter = vGirderNames.cbegin();
   iter++;
   const auto& end = vGirderNames.cend();
   for (; iter != end; iter++)
   {
      const auto& strGirderName(*iter);
      pGirderEntry = GetGirderEntry(strGirderName.c_str());
      factory = pGirderEntry->GetBeamFactory();
      const auto& dimensions = pGirderEntry->GetDimensions();
      Float64 smin, smax;
      factory->GetAllowableSpacingRange(dimensions, deckType, spacingType, &smin, &smax);
      if (!InRange(Smin, smin, Smax) && !InRange(Smin, smax, Smax))
      {
         return false;
      }
   }
   return true;
}

void CProjectAgentImp::SetGirderSpacing(PierIndexType pierIdx,pgsTypes::PierFaceType face,const CGirderSpacing2& spacing)
{
   m_Check.Pier(pierIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder spacing"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   CGirderSpacing2* pSpacing = pPier->GetGirderSpacing(face);

   if ( *pSpacing != spacing )
   {
      *pSpacing = spacing;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetGirderSpacingAtStartOfGroup(GroupIndexType grpIdx,const CGirderSpacing2& spacing)
{
   m_Check.Group(grpIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder spacing at start of group"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
   CPierData2* pPier = pGroup->GetPier(pgsTypes::metStart);
   PierIndexType pierIdx = pPier->GetIndex();
   SetGirderSpacing(pierIdx,pgsTypes::Ahead,spacing);

   edit.Commit();
}

void CProjectAgentImp::SetGirderSpacingAtEndOfGroup(GroupIndexType grpIdx,const CGirderSpacing2& spacing)
{
   m_Check.Group(grpIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder spacing at end of group"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
   CPierData2* pPier = pGroup->GetPier(pgsTypes::metEnd);
   PierIndexType pierIdx = pPier->GetIndex();
   SetGirderSpacing(pierIdx,pgsTypes::Back,spacing);

   edit.Commit();
}

void CProjectAgentImp::SetGirderName(const CGirderKey& girderKey, LPCTSTR strGirderName)
{
   m_Check.Girder(girderKey);
   m_Check.GirderEntry(strGirderName);
   if (m_BridgeDescription.UseSameGirderForEntireBridge())
   {
      PGS_THROW_INPUT(InvalidValue, _T("The bridge uses the same type of girder everywhere, so the type can't be changed for one girder."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder name"));

   CSplicedGirderData* pGirder = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex);

   if ( std::_tstring(pGirder->GetGirderName()) != std::_tstring(strGirderName) )
   {
      CBridgeLibraryEntryScope entries(*this);

      GirderIndexType gdrIdx = pGirder->GetIndex();
      GroupIndexType girderTypeGroupIdx = pGirder->GetGirderGroup()->CreateGirderTypeGroup(girderKey.girderIndex,girderKey.girderIndex);
      pGirder->GetGirderGroup()->SetGirderName(girderTypeGroupIdx,strGirderName);

      entries.UseAgain();

#if defined _DEBUG
      ATLASSERT( pGirder->GetGirderLibraryEntry()->GetName() == std::_tstring(pGirder->GetGirderName()) );
#endif

      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetGirderGroup(GroupIndexType grpIdx,const CGirderGroupData& girderGroup)
{
   m_Check.Group(grpIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder group"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
   if ( *pGroup != girderGroup )
   {
      CBridgeLibraryEntryScope entries(*this);
      pGroup->CopyGirderGroupData(&girderGroup,true/*copy data only*/);
      entries.UseAgain();

      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetGirderCount(GroupIndexType grpIdx,GirderIndexType nGirders)
{
   m_Check.Group(grpIdx);
   m_Check.InRange((Float64)nGirders, 1, MAX_GIRDERS_PER_SPAN, _T("number of girders"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder count"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
   if ( pGroup->GetGirderCount() != nGirders )
   {
      CBridgeLibraryEntryScope entries(*this);
      
      pGroup->SetGirderCount(nGirders);

      entries.UseAgain();
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBoundaryCondition(PierIndexType pierIdx,pgsTypes::BoundaryConditionType connectionType)
{
   m_Check.BoundaryPier(pierIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set boundary condition"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   if ( pPier->GetBoundaryConditionType() != connectionType )
   {
      pPier->SetBoundaryConditionType(connectionType);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBoundaryCondition(PierIndexType pierIdx,pgsTypes::PierSegmentConnectionType connectionType,EventIndexType castClosureEventIdx)
{
   m_Check.InteriorPier(pierIdx);
   m_Check.EventOrNone(castClosureEventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set boundary condition"));

   CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
   if ( pPier->GetSegmentConnectionType() != connectionType )
   {
      pPier->SetSegmentConnectionType(connectionType,castClosureEventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBoundaryCondition(SupportIndexType tsIdx, pgsTypes::TemporarySupportType supportType)
{
   m_Check.TemporarySupport(tsIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set boundary condition"));

   CTemporarySupportData* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   if (pTS->GetSupportType() != supportType)
   {
      pTS->SetSupportType(supportType);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetBoundaryCondition(SupportIndexType tsIdx, pgsTypes::TempSupportSegmentConnectionType connectionType, EventIndexType castClosureEventIdx)
{
   m_Check.TemporarySupport(tsIdx);
   m_Check.EventOrNone(castClosureEventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set boundary condition"));

   CTemporarySupportData* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   if (pTS->GetConnectionType() != connectionType)
   {
      pTS->SetConnectionType(connectionType, castClosureEventIdx);
      Fire_BridgeChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::DeletePier(PierIndexType pierIdx,pgsTypes::PierFaceType faceForSpan)
{
   m_Check.Pier(pierIdx);
   if ((faceForSpan == pgsTypes::Back && pierIdx == 0) || (faceForSpan == pgsTypes::Ahead && pierIdx == m_BridgeDescription.GetSpanCount()))
   {
      PGS_THROW_INPUT(InvalidValue, _T("There isn't a span on this side of the pier."), { {_T("pier"), pierIdx} });
   }

   if ( m_BridgeDescription.GetSpanCount() < 2 )
   {
      PGS_THROW_INPUT(BridgeCantBeBuilt, _T("The last span can't be removed."));
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Delete pier"));

   SpanIndexType spanIdx;
   pgsTypes::RemovePierType removePierType;

   if (faceForSpan == pgsTypes::Back )
   {
      spanIdx = pierIdx - 1;
      removePierType = pgsTypes::NextPier;
   }
   else
   {
      spanIdx = pierIdx;
      removePierType = pgsTypes::PrevPier;
   }

   CBridgeLibraryEntryScope entries(*this);

   m_BridgeDescription.RemoveSpan(spanIdx,removePierType);

   entries.UseAgain();

   CBridgeChangedHint* pHint = new CBridgeChangedHint;
   pHint->PierIdx = pierIdx;
   pHint->PierFace = faceForSpan;
   pHint->bAdded = false;
   Fire_BridgeChanged(pHint);

   edit.Commit();
}

void CProjectAgentImp::InsertSpan(PierIndexType refPierIdx,pgsTypes::PierFaceType pierFace,Float64 spanLength,const CSpanData2* pSpanData,const CPierData2* pPierData,bool bCreateNewGroup,EventIndexType eventIdx)
{
   m_Check.Pier(refPierIdx);
   m_Check.Positive(spanLength, _T("span length"));
   m_Check.EventOrNone(eventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Insert span"));

   CBridgeLibraryEntryScope entries(*this);
   
   m_BridgeDescription.InsertSpan(refPierIdx,pierFace,spanLength,pSpanData,pPierData,bCreateNewGroup,eventIdx);
   
   entries.UseAgain();

   CBridgeChangedHint* pHint = new CBridgeChangedHint;
   pHint->PierIdx = refPierIdx;
   pHint->PierFace = pierFace;
   pHint->bAdded = true;
   Fire_BridgeChanged(pHint);

   edit.Commit();
}

void CProjectAgentImp::InsertTemporarySupport(CTemporarySupportData* pTSData,EventIndexType erectionEventIdx,EventIndexType removalEventIdx,EventIndexType castClosureJointEventIdx)
{
   PRECONDITION_NOT_NULL(pTSData);
   m_Check.EventOrNone(erectionEventIdx);
   m_Check.EventOrNone(removalEventIdx);
   m_Check.EventOrNone(castClosureJointEventIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Insert temporary support"));

   CBridgeLibraryEntryScope entries(*this); // segments are split or joined
   m_BridgeDescription.AddTemporarySupport(pTSData,erectionEventIdx,removalEventIdx,castClosureJointEventIdx);
   entries.UseAgain();
   Fire_BridgeChanged();

   edit.Commit();
}

void CProjectAgentImp::DeleteTemporarySupportByIndex(SupportIndexType tsIdx)
{
   m_Check.TemporarySupport(tsIdx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete temporary support"));

   CBridgeLibraryEntryScope entries(*this); // segments are split or joined
   m_BridgeDescription.RemoveTemporarySupportByIndex(tsIdx);
   entries.UseAgain();
   Fire_BridgeChanged();

   edit.Commit();
}

void CProjectAgentImp::DeleteTemporarySupportByID(SupportIDType tsID)
{
   m_Check.TemporarySupportID(tsID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete temporary support"));

   CBridgeLibraryEntryScope entries(*this); // segments are split or joined
   m_BridgeDescription.RemoveTemporarySupportByID(tsID);
   entries.UseAgain();
   Fire_BridgeChanged();

   edit.Commit();
}

void CProjectAgentImp::SetLiveLoadDistributionFactorMethod(pgsTypes::DistributionFactorMethod method)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set live load distribution factor method"));

   if ( m_BridgeDescription.GetDistributionFactorMethod() != method )
   {
      m_BridgeDescription.SetDistributionFactorMethod(method);
      Fire_LiveLoadChanged();
   }

   edit.Commit();
}

pgsTypes::DistributionFactorMethod CProjectAgentImp::GetLiveLoadDistributionFactorMethod() const
{
   return m_BridgeDescription.GetDistributionFactorMethod();
}

void CProjectAgentImp::UseSameNumberOfGirdersInAllGroups(bool bUseSame)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Use same number of girders in all groups"));

   if ( m_BridgeDescription.UseSameNumberOfGirdersInAllGroups() != bUseSame )
   {
      CBridgeLibraryEntryScope entries(*this);

      m_BridgeDescription.UseSameNumberOfGirdersInAllGroups(bUseSame);

      entries.UseAgain();

      Fire_BridgeChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::UseSameNumberOfGirdersInAllGroups() const
{
   return m_BridgeDescription.UseSameNumberOfGirdersInAllGroups();
}

void CProjectAgentImp::SetGirderCount(GirderIndexType nGirders)
{
   m_Check.InRange((Float64)nGirders, 1, MAX_GIRDERS_PER_SPAN, _T("number of girders"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder count"));

   if ( m_BridgeDescription.GetGirderCount() != nGirders )
   {
      CBridgeLibraryEntryScope entries(*this); // the added girders have the entries of the girder they are copied from
      m_BridgeDescription.SetGirderCount(nGirders);
      entries.UseAgain();
      if ( m_BridgeDescription.UseSameNumberOfGirdersInAllGroups() )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
}

void CProjectAgentImp::UseSameGirderForEntireBridge(bool bSame)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Use same girder for entire bridge"));

   if ( m_BridgeDescription.UseSameGirderForEntireBridge() != bSame )
   {
      CBridgeLibraryEntryScope entries(*this);
      
      m_BridgeDescription.UseSameGirderForEntireBridge(bSame);
      
      entries.UseAgain();

      Fire_BridgeChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::UseSameGirderForEntireBridge() const
{
   return m_BridgeDescription.UseSameGirderForEntireBridge();
}

void CProjectAgentImp::SetGirderName(LPCTSTR strGirderName)
{
   m_Check.GirderEntry(strGirderName);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder name"));

   if (std::_tstring(m_BridgeDescription.GetGirderName()) != std::_tstring(strGirderName))
   {
      CBridgeLibraryEntryScope entries(*this);
      
      m_BridgeDescription.SetGirderName(strGirderName);
      
      entries.UseAgain();

      if ( m_BridgeDescription.UseSameGirderForEntireBridge() )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
}

void CProjectAgentImp::SetGirderSpacingType(pgsTypes::SupportedBeamSpacing sbs)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder spacing type"));

   if ( m_BridgeDescription.GetGirderSpacingType() != sbs )
   {
      m_BridgeDescription.SetGirderSpacingType(sbs);
      m_BridgeDescription.AddMissingCastLongitudinalJointEvent();
      Fire_BridgeChanged();
   }

   edit.Commit();
}

pgsTypes::SupportedBeamSpacing CProjectAgentImp::GetGirderSpacingType() const
{
   return m_BridgeDescription.GetGirderSpacingType();
}

void CProjectAgentImp::SetGirderSpacing(Float64 spacing)
{
   m_Check.NotNegative(spacing, _T("girder spacing"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder spacing"));

   if ( !IsEqual(m_BridgeDescription.GetGirderSpacing(),spacing) )
   {
      m_BridgeDescription.SetGirderSpacing(spacing);
      if ( IsBridgeSpacing(m_BridgeDescription.GetGirderSpacingType()) )
      {
         m_BridgeDescription.AddMissingCastLongitudinalJointEvent();
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
}

void CProjectAgentImp::SetMeasurementType(pgsTypes::MeasurementType mt)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set measurement type"));

   if ( m_BridgeDescription.GetMeasurementType() != mt )
   {
      m_BridgeDescription.SetMeasurementType(mt);
      if ( IsBridgeSpacing(m_BridgeDescription.GetGirderSpacingType()) )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
}

pgsTypes::MeasurementType CProjectAgentImp::GetMeasurementType() const
{
   return m_BridgeDescription.GetMeasurementType();
}


void CProjectAgentImp::SetMeasurementLocation(pgsTypes::MeasurementLocation ml)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set measurement location"));

   if ( m_BridgeDescription.GetMeasurementLocation() != ml )
   {
      m_BridgeDescription.SetMeasurementLocation(ml);
      if ( IsBridgeSpacing(m_BridgeDescription.GetGirderSpacingType()) )
      {
         Fire_BridgeChanged();
      }
   }

   edit.Commit();
}

pgsTypes::MeasurementLocation CProjectAgentImp::GetMeasurementLocation() const
{
   return  m_BridgeDescription.GetMeasurementLocation();
}

////////////////////////////////////////////////////////////////////////
// ISegmentData Methods
//
const WBFL::Materials::PsStrand* CProjectAgentImp::GetStrandMaterial(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType) const
{
   ATLASSERT(strandType != pgsTypes::Permanent);

   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   const CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);

   return pSegment->Strands.GetStrandMaterial(strandType);
}

void CProjectAgentImp::SetStrandMaterial(const CSegmentKey& segmentKey,pgsTypes::StrandType type,const WBFL::Materials::PsStrand* pMaterial)
{
   m_Check.Segment(segmentKey);
   PRECONDITION_NOT_NULL(pMaterial);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set strand material"));

   if ( type == pgsTypes::Permanent )
   {
      type = pgsTypes::Straight;
   }

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);
   if ( pSegment->Strands.GetStrandMaterial(type) != pMaterial )
   {
      pSegment->Strands.SetStrandMaterial(type,pMaterial);
      m_bUpdateJackingForce = true;
      Fire_GirderChanged(segmentKey,GCH_STRAND_MATERIAL);
   }

   edit.Commit();
}

const CGirderMaterial* CProjectAgentImp::GetSegmentMaterial(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->Material;
}

void CProjectAgentImp::SetSegmentMaterial(const CSegmentKey& segmentKey,const CGirderMaterial& material)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment material"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->Material != material )
   {
      pSegment->Material = material;
      Fire_GirderChanged(segmentKey,GCH_CONCRETE);
   }

   edit.Commit();
}

const CStrandData* CProjectAgentImp::GetStrandData(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->Strands;
}

void CProjectAgentImp::SetStrandData(const CSegmentKey& segmentKey,const CStrandData& strands)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set strand data"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->Strands != strands )
   {
      pSegment->Strands = strands;
      Fire_GirderChanged(segmentKey,GCH_PRESTRESSING_CONFIGURATION);
   }

   edit.Commit();
}

const CSegmentPTData* CProjectAgentImp::GetSegmentPTData(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->Tendons;
}

void CProjectAgentImp::SetSegmentPTData(const CSegmentKey& segmentKey,const CSegmentPTData& tendons)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment PT data"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->Tendons != tendons )
   {
      CBridgeLibraryEntryScope entries(*this);
      pSegment->Tendons = tendons;
      entries.UseAgain();
      Fire_GirderChanged(segmentKey,GCH_PRESTRESSING_CONFIGURATION);
   }

   edit.Commit();
}

const CHandlingData* CProjectAgentImp::GetHandlingData(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->HandlingData;
}

void CProjectAgentImp::ConvertLegacyDebondData(CPrecastSegmentData* pSegment, const GirderLibraryEntry* pGdrEntry)
{
   if (IsDirectStrandModel(pSegment->Strands.GetStrandDefinitionType()))
   {
      return;
   }

   // legacy versions only had straight debonding
   auto rdebonds = pSegment->Strands.GetDebonding(pgsTypes::Straight);

   std::vector<CDebondData>::iterator it = rdebonds.begin();
   std::vector<CDebondData>::iterator itend = rdebonds.end();
   while(it != itend)
   {
      bool found = true;
      if (it->needsConversion)
      {
         // debond data comes from old version where strand id's (of total straight strands) were used
         found = false;
         StrandIndexType strandIdx = (StrandIndexType)(it->strandTypeGridIdx);
         ATLASSERT(strandIdx != INVALID_INDEX);
         // Determine grid index from the strand index
         StrandIndexType nStrands = 0;
         GridIndexType nGridSize = pGdrEntry->GetNumStraightStrandCoordinates();
         for (GridIndexType gridIdx = 0; gridIdx < nGridSize; gridIdx++)
         {
            Float64 xs, ys, xe, ye;
            bool bIsDebondable;
            pGdrEntry->GetStraightStrandCoordinates(gridIdx, &xs, &ys, &xe, &ye, &bIsDebondable);
            nStrands += (0.0 < xs || 0.0 < xe) ? 2 : 1; // number of strands at location
            if (strandIdx < nStrands)
            {
               // found our strand - make conversion if it's debondable
               if (bIsDebondable)
               {
                  it->strandTypeGridIdx = gridIdx;
                  found = true;
               }

               break;
            }
         }
      }

      if (!found)
      {
         // debonded strand not found - could be due to a library change, but assert for testing purposes
         ATLASSERT(false);
         rdebonds.erase(it);
         it = rdebonds.begin();  // restart loop
         itend = rdebonds.end();
      }
      else
      {
         it++;
      }
   }

   pSegment->Strands.SetDebonding(pgsTypes::Straight, rdebonds);
}

void CProjectAgentImp::ConvertLegacyExtendedStrandData(CPrecastSegmentData* pSegment, const GirderLibraryEntry* pGdrEntry)
{
   if ( pSegment->Strands.m_bConvertExtendedStrands == false )
   {
      return; // no conversion needed
   }

   for ( int i = 0; i < 2; i++ )
   {
      pgsTypes::MemberEndType endType = (pgsTypes::MemberEndType)i;

      // legacy versions only had straight extended strands
      const std::vector<GridIndexType>& oldExtendStrands( pSegment->Strands.GetExtendedStrands(pgsTypes::Straight,endType) );
      std::vector<GridIndexType> newExtendedStrands;

      std::vector<GridIndexType>::const_iterator it(oldExtendStrands.begin());
      std::vector<GridIndexType>::const_iterator itend(oldExtendStrands.end());
      while(it != itend)
      {
         // extended strand data comes from old version where strand index (of total straight strands) were used
         StrandIndexType strandIdx = (StrandIndexType)(*it);
         ATLASSERT(strandIdx != INVALID_INDEX);

         // Determine grid index from the strand index
         StrandIndexType nStrands = 0;
         GridIndexType nGridSize = pGdrEntry->GetNumStraightStrandCoordinates();
         for (GridIndexType gridIdx = 0; gridIdx < nGridSize; gridIdx++)
         {
            Float64 xs, ys, xe, ye;
            bool bIsDebondable;
            pGdrEntry->GetStraightStrandCoordinates(gridIdx, &xs, &ys, &xe, &ye, &bIsDebondable);

            StrandIndexType nStrandsAtGridPosition = (0.0 < xs || 0.0 < xe) ? 2 : 1;
            nStrands += nStrandsAtGridPosition;
            if (strandIdx < nStrands)
            {
               newExtendedStrands.push_back(gridIdx);
               if ( 1 < nStrandsAtGridPosition )
               {
                  // if there are 2 strands for this grid position, skip the next
                  // extended strand (it is the companion to the one we just dealt with)
                  it++;
               }
               break;
            }
         }

         it++;
      }
      std::sort(newExtendedStrands.begin(),newExtendedStrands.end());
      pSegment->Strands.SetExtendedStrands(pgsTypes::Straight,endType,newExtendedStrands);
   }
}

void CProjectAgentImp::SetHandlingData(const CSegmentKey& segmentKey,const CHandlingData& handling)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set handling data"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->HandlingData != handling )
   {
      CBridgeLibraryEntryScope entries(*this);
      pSegment->HandlingData = handling;
      entries.UseAgain();

      Fire_GirderChanged(segmentKey,GCH_LIFTING_CONFIGURATION | GCH_SHIPPING_CONFIGURATION);
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// IShear Methods
//
std::_tstring CProjectAgentImp::GetSegmentStirrupMaterial(const CSegmentKey& segmentKey) const
{
   const CShearData2* pShearData = GetSegmentShearData(segmentKey);
   return WBFL::LRFD::RebarPool::GetMaterialName(pShearData->ShearBarType,pShearData->ShearBarGrade);
}

void CProjectAgentImp::GetSegmentStirrupMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type& type,WBFL::Materials::Rebar::Grade& grade) const
{
   const CShearData2* pShearData = GetSegmentShearData(segmentKey);
   type = pShearData->ShearBarType;
   grade = pShearData->ShearBarGrade;
}

void CProjectAgentImp::SetSegmentStirrupMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type type,WBFL::Materials::Rebar::Grade grade)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment stirrup material"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->ShearData.ShearBarType != type || pSegment->ShearData.ShearBarGrade != grade)
   {
      pSegment->ShearData.ShearBarType = type;
      pSegment->ShearData.ShearBarGrade = grade;
      Fire_GirderChanged(segmentKey,GCH_STIRRUPS);
   }

   edit.Commit();
}

const CShearData2* CProjectAgentImp::GetSegmentShearData(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->ShearData;
}

void CProjectAgentImp::SetSegmentShearData(const CSegmentKey& segmentKey,const CShearData2& shearData)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment shear data"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->ShearData != shearData )
   {
      pSegment->ShearData = shearData;
      Fire_GirderChanged(segmentKey,GCH_STIRRUPS);
   }

   edit.Commit();
}

std::_tstring CProjectAgentImp::GetClosureJointStirrupMaterial(const CClosureKey& closureKey) const
{
   const CShearData2* pShearData = GetClosureJointShearData(closureKey);
   return WBFL::LRFD::RebarPool::GetMaterialName(pShearData->ShearBarType,pShearData->ShearBarGrade);
}

void CProjectAgentImp::GetClosureJointStirrupMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type& type,WBFL::Materials::Rebar::Grade& grade) const
{
   const CShearData2* pShearData = GetClosureJointShearData(closureKey);
   type = pShearData->ShearBarType;
   grade = pShearData->ShearBarGrade;
}

void CProjectAgentImp::SetClosureJointStirrupMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type type,WBFL::Materials::Rebar::Grade grade)
{
   m_Check.ClosureJoint(closureKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set closure joint stirrup material"));

   CPrecastSegmentData* pSegment = GetSegment(closureKey);
   CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   if ( pClosureJoint->GetStirrups().ShearBarType != type || pClosureJoint->GetStirrups().ShearBarGrade != grade)
   {
      pClosureJoint->GetStirrups().ShearBarType = type;
      pClosureJoint->GetStirrups().ShearBarGrade = grade;
      Fire_GirderChanged(closureKey,GCH_STIRRUPS);
   }

   edit.Commit();
}

const CShearData2* CProjectAgentImp::GetClosureJointShearData(const CClosureKey& closureKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(closureKey);
   const CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   if ( pClosureJoint == nullptr )
   {
      return nullptr;
   }

   return &pClosureJoint->GetStirrups();
}

void CProjectAgentImp::SetClosureJointShearData(const CClosureKey& closureKey,const CShearData2& shearData)
{
   m_Check.ClosureJoint(closureKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set closure joint shear data"));

   CPrecastSegmentData* pSegment = GetSegment(closureKey);
   CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   if ( pClosureJoint && pClosureJoint->GetStirrups() != shearData )
   {
      pClosureJoint->SetStirrups(shearData);
      Fire_GirderChanged(closureKey,GCH_STIRRUPS);
   }

   edit.Commit();
}

const CShearData2* CProjectAgentImp::GetSegmentShearLibraryData(const CSegmentKey& segmentKey, bool& bIsEqualityWarning) const
{
   const CSplicedGirderData* pGirder = GetGirder(segmentKey);
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();

   bIsEqualityWarning = pGirderEntry->DoWarnForTransReinfEquality();
   return &(pGirderEntry->GetShearData());
}

/////////////////////////////////////////////////
// ILongitudinalRebar
std::_tstring CProjectAgentImp::GetSegmentLongitudinalRebarMaterial(const CSegmentKey& segmentKey) const
{
   const CLongitudinalRebarData* pLRD = GetSegmentLongitudinalRebarData(segmentKey);
   return WBFL::LRFD::RebarPool::GetMaterialName(pLRD->BarType,pLRD->BarGrade);
}

void CProjectAgentImp::GetSegmentLongitudinalRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type& type,WBFL::Materials::Rebar::Grade& grade) const
{
   const CLongitudinalRebarData* pLRD = GetSegmentLongitudinalRebarData(segmentKey);
   grade = pLRD->BarGrade;
   type = pLRD->BarType;
}

void CProjectAgentImp::SetSegmentLongitudinalRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type type,WBFL::Materials::Rebar::Grade grade)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment longitudinal rebar material"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->LongitudinalRebarData.BarGrade != grade || pSegment->LongitudinalRebarData.BarType != type )
   {
      pSegment->LongitudinalRebarData.BarGrade = grade;
      pSegment->LongitudinalRebarData.BarType = type;
      Fire_GirderChanged(segmentKey,GCH_LONGITUDINAL_REBAR);
   }

   edit.Commit();
}

const CLongitudinalRebarData* CProjectAgentImp::GetSegmentLongitudinalRebarData(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return &pSegment->LongitudinalRebarData;
}

void CProjectAgentImp::SetSegmentLongitudinalRebarData(const CSegmentKey& segmentKey,const CLongitudinalRebarData& data)
{
   m_Check.Segment(segmentKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set segment longitudinal rebar data"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->LongitudinalRebarData != data )
   {
      pSegment->LongitudinalRebarData = data;
      Fire_GirderChanged(segmentKey,GCH_LONGITUDINAL_REBAR);
   }

   edit.Commit();
}

std::_tstring CProjectAgentImp::GetClosureJointLongitudinalRebarMaterial(const CClosureKey& closureKey) const
{
   const CLongitudinalRebarData* pLRD = GetClosureJointLongitudinalRebarData(closureKey);
   return WBFL::LRFD::RebarPool::GetMaterialName(pLRD->BarType,pLRD->BarGrade);
}

void CProjectAgentImp::GetClosureJointLongitudinalRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type& type,WBFL::Materials::Rebar::Grade& grade) const
{
   const CLongitudinalRebarData* pLRD = GetClosureJointLongitudinalRebarData(closureKey);
   grade = pLRD->BarGrade;
   type = pLRD->BarType;
}

void CProjectAgentImp::SetClosureJointLongitudinalRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type type,WBFL::Materials::Rebar::Grade grade)
{
   m_Check.ClosureJoint(closureKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set closure joint longitudinal rebar material"));

   CPrecastSegmentData* pSegment = GetSegment(closureKey);
   CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   if ( pClosureJoint->GetRebar().BarGrade != grade || pClosureJoint->GetRebar().BarType != type )
   {
      pClosureJoint->GetRebar().BarGrade = grade;
      pClosureJoint->GetRebar().BarType = type;
      Fire_GirderChanged(closureKey,GCH_LONGITUDINAL_REBAR);
   }

   edit.Commit();
}

const CLongitudinalRebarData* CProjectAgentImp::GetClosureJointLongitudinalRebarData(const CClosureKey& closureKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(closureKey);
   const CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   return &pClosureJoint->GetRebar();
}

void CProjectAgentImp::SetClosureJointLongitudinalRebarData(const CClosureKey& closureKey,const CLongitudinalRebarData& data)
{
   m_Check.ClosureJoint(closureKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set closure joint longitudinal rebar data"));

   CPrecastSegmentData* pSegment = GetSegment(closureKey);
   CClosureJointData* pClosureJoint = pSegment->GetClosureJoint(pgsTypes::metEnd);
   if ( pClosureJoint->GetRebar() != data )
   {
      pClosureJoint->GetRebar() = data;
      Fire_GirderChanged(closureKey,GCH_LONGITUDINAL_REBAR);
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// ISegmentLifting Methods
//
Float64 CProjectAgentImp::GetLeftLiftingLoopLocation(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return pSegment->HandlingData.LeftLiftPoint;
}

Float64 CProjectAgentImp::GetRightLiftingLoopLocation(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return pSegment->HandlingData.RightLiftPoint;
}

void CProjectAgentImp::SetLiftingLoopLocations(const CSegmentKey& segmentKey,Float64 left,Float64 right)
{
   m_Check.Segment(segmentKey);
   m_Check.Number(left, _T("left lifting point"));
   m_Check.Number(right, _T("right lifting point"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set lifting loop locations"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( !IsEqual(pSegment->HandlingData.LeftLiftPoint,left) ||
        !IsEqual(pSegment->HandlingData.RightLiftPoint,right) )
   {
      pSegment->HandlingData.LeftLiftPoint = left;
      pSegment->HandlingData.RightLiftPoint = right;
      Fire_GirderChanged(segmentKey,GCH_LIFTING_CONFIGURATION);
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// ISegmentHauling Methods
//

Float64 CProjectAgentImp::GetTrailingOverhang(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return pSegment->HandlingData.TrailingSupportPoint;
}

Float64 CProjectAgentImp::GetLeadingOverhang(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return pSegment->HandlingData.LeadingSupportPoint;
}

void CProjectAgentImp::SetTruckSupportLocations(const CSegmentKey& segmentKey,Float64 trailing,Float64 leading)
{
   m_Check.Segment(segmentKey);
   m_Check.Number(trailing, _T("trailing support point"));
   m_Check.Number(leading, _T("leading support point"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set truck support locations"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( !IsEqual(pSegment->HandlingData.TrailingSupportPoint,trailing) ||
        !IsEqual(pSegment->HandlingData.LeadingSupportPoint,leading) )
   {
      pSegment->HandlingData.TrailingSupportPoint = trailing;
      pSegment->HandlingData.LeadingSupportPoint = leading;
      Fire_GirderChanged(segmentKey,GCH_SHIPPING_CONFIGURATION);
   }

   edit.Commit();
}

LPCTSTR CProjectAgentImp::GetHaulTruck(const CSegmentKey& segmentKey) const
{
   const CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   return pSegment->HandlingData.HaulTruckName.c_str();
}

void CProjectAgentImp::SetHaulTruck(const CSegmentKey& segmentKey,LPCTSTR lpszHaulTruck)
{
   m_Check.Segment(segmentKey);
   m_Check.HaulTruckEntry(lpszHaulTruck);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set haul truck"));

   CPrecastSegmentData* pSegment = GetSegment(segmentKey);
   if ( pSegment->HandlingData.HaulTruckName != std::_tstring(lpszHaulTruck) )
   {
      CBridgeLibraryEntryScope entries(*this);
      pSegment->HandlingData.HaulTruckName = lpszHaulTruck;
      entries.UseAgain();

      Fire_GirderChanged(segmentKey,GCH_SHIPPING_CONFIGURATION);
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// IRatingSpecification Methods
//
bool CProjectAgentImp::IsRatingEnabled() const
{
   for (int i = 0; i < (int)pgsTypes::lrLoadRatingTypeCount; i++)
   {
      pgsTypes::LoadRatingType ratingType = (pgsTypes::LoadRatingType)i;
      if (m_Rating.bEnableRating[ratingType])
      {
         return true;
      }
   }
   return false;
}

bool CProjectAgentImp::IsRatingEnabled(pgsTypes::LoadRatingType ratingType) const
{
   return m_Rating.bEnableRating[ratingType];
}

void CProjectAgentImp::EnableRating(pgsTypes::LoadRatingType ratingType,bool bEnable)
{
   m_Check.EnumIndex(ratingType, pgsTypes::lrLoadRatingTypeCount, _T("load rating type"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Enable rating"));

   if ( m_Rating.bEnableRating[ratingType] != bEnable )
   {
      m_Rating.bEnableRating[ratingType] = bEnable;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

std::_tstring CProjectAgentImp::GetRatingSpecification() const
{
   return m_Rating.Name;
}

void CProjectAgentImp::SetRatingSpecification(const std::_tstring& spec)
{
   m_Check.RatingEntry(spec);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set rating specification"));

   if ( m_Rating.Name != spec )
   {
      InitRatingSpecification(spec);
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

void CProjectAgentImp::IncludePedestrianLiveLoad(bool bInclude)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Include pedestrian live load"));

   if ( m_Rating.bIncludePedestrianLiveLoad != bInclude )
   {
      m_Rating.bIncludePedestrianLiveLoad = bInclude;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

bool CProjectAgentImp::IncludePedestrianLiveLoad() const
{
   return m_Rating.bIncludePedestrianLiveLoad;
}

void CProjectAgentImp::SetADTT(Int16 adtt)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set ADTT"));

   if ( m_Rating.ADTT != adtt )
   {
      m_Rating.ADTT = adtt;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Int16 CProjectAgentImp::GetADTT() const
{
   return m_Rating.ADTT;
}

void CProjectAgentImp::SetGirderConditionFactor(const CSegmentKey& girderKey,pgsTypes::ConditionFactorType conditionFactorType,Float64 conditionFactor)
{
   m_Check.Girder(girderKey);
   m_Check.Positive(conditionFactor, _T("condition factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder condition factor"));

   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(girderKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);

   if ( pGirder->GetConditionFactorType() != conditionFactorType || !IsEqual(pGirder->GetConditionFactor(),conditionFactor) )
   {
      pGirder->SetConditionFactorType(conditionFactorType);
      pGirder->SetConditionFactor(conditionFactor);
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

void CProjectAgentImp::GetGirderConditionFactor(const CSegmentKey& girderKey,pgsTypes::ConditionFactorType* pConditionFactorType,Float64 *pConditionFactor) const
{
   const CSplicedGirderData* pGirder = GetGirder(girderKey);
   *pConditionFactor = pGirder->GetConditionFactor();
   *pConditionFactorType = pGirder->GetConditionFactorType();
}

Float64 CProjectAgentImp::GetGirderConditionFactor(const CSegmentKey& girderKey) const
{
   const CSplicedGirderData* pGirder = GetGirder(girderKey);
   return pGirder->GetConditionFactor();
}

void CProjectAgentImp::SetDeckConditionFactor(pgsTypes::ConditionFactorType conditionFactorType,Float64 conditionFactor)
{
   m_Check.Positive(conditionFactor, _T("condition factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set deck condition factor"));

   CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();

   if ( pDeck->Condition != conditionFactorType || !IsEqual(pDeck->ConditionFactor,conditionFactor) )
   {
      pDeck->Condition = conditionFactorType;
      pDeck->ConditionFactor = conditionFactor;

      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

void CProjectAgentImp::GetDeckConditionFactor(pgsTypes::ConditionFactorType* pConditionFactorType,Float64 *pConditionFactor) const
{
   const CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();
   *pConditionFactorType = pDeck->Condition;
   *pConditionFactor     = pDeck->ConditionFactor;
}

Float64 CProjectAgentImp::GetDeckConditionFactor() const
{
   const CDeckDescription2* pDeck = m_BridgeDescription.GetDeckDescription();
   return pDeck->ConditionFactor;
}

void CProjectAgentImp::SetSystemFactorFlexure(Float64 sysFactor)
{
   m_Check.Positive(sysFactor, _T("system factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set system factor flexure"));

   if ( !IsEqual(m_Rating.SystemFactorFlexure,sysFactor) )
   {
      m_Rating.SystemFactorFlexure = sysFactor;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetSystemFactorFlexure() const
{
   return m_Rating.SystemFactorFlexure;
}

void CProjectAgentImp::SetSystemFactorShear(Float64 sysFactor)
{
   m_Check.Positive(sysFactor, _T("system factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set system factor shear"));

   if ( !IsEqual(m_Rating.SystemFactorShear,sysFactor) )
   {
      m_Rating.SystemFactorShear = sysFactor;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetSystemFactorShear() const
{
   return m_Rating.SystemFactorShear;
}

void CProjectAgentImp::SetDeadLoadFactor(pgsTypes::LimitState ls,Float64 gDC)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gDC, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set dead load factor"));

   if ( !IsEqual(m_Rating.gDC[ls],gDC) )
   {
      m_Rating.gDC[ls] = gDC;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetDeadLoadFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gDC[ls];
}

void CProjectAgentImp::SetWearingSurfaceFactor(pgsTypes::LimitState ls,Float64 gDW)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gDW, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set wearing surface factor"));

   if ( !IsEqual(m_Rating.gDW[ls],gDW) )
   {
      m_Rating.gDW[ls] = gDW;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetWearingSurfaceFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gDW[ls];
}

void CProjectAgentImp::SetCreepFactor(pgsTypes::LimitState ls,Float64 gCR)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gCR, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set creep factor"));

   if ( !IsEqual(m_Rating.gCR[ls],gCR) )
   {
      m_Rating.gCR[ls] = gCR;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetCreepFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gCR[ls];
}

void CProjectAgentImp::SetShrinkageFactor(pgsTypes::LimitState ls,Float64 gSH)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gSH, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set shrinkage factor"));

   if ( !IsEqual(m_Rating.gSH[ls],gSH) )
   {
      m_Rating.gSH[ls] = gSH;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetShrinkageFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gSH[ls];
}


void CProjectAgentImp::SetRelaxationFactor(pgsTypes::LimitState ls,Float64 gRE)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gRE, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set relaxation factor"));

   if ( !IsEqual(m_Rating.gRE[ls],gRE) )
   {
      m_Rating.gRE[ls] = gRE;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetRelaxationFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gRE[ls];
}

void CProjectAgentImp::SetSecondaryEffectsFactor(pgsTypes::LimitState ls,Float64 gPS)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gPS, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set secondary effects factor"));

   if ( !IsEqual(m_Rating.gPS[ls],gPS) )
   {
      m_Rating.gPS[ls] = gPS;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetSecondaryEffectsFactor(pgsTypes::LimitState ls) const
{
   return m_Rating.gPS[ls];
}

void CProjectAgentImp::SetLiveLoadFactor(pgsTypes::LimitState ls,Float64 gLL)
{
   m_Check.EnumIndex(ls, pgsTypes::LimitStateCount, _T("limit state"));
   m_Check.Number(gLL, _T("load factor"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set live load factor"));

   if ( !IsEqual(m_Rating.gLL[ls],gLL) )
   {
      m_Rating.gLL[ls] = gLL;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetLiveLoadFactor(pgsTypes::LimitState ls,bool bResolveIfDefault) const
{
   const RatingLibraryEntry* pRatingEntry = GetRatingEntry( m_Rating.Name.c_str() );
   return GetLiveLoadFactor(ls,GetSpecialPermitType(),GetADTT(),pRatingEntry,bResolveIfDefault);
}

Float64 CProjectAgentImp::GetLiveLoadFactor(pgsTypes::LimitState ls,pgsTypes::SpecialPermitType specialPermitType,Int16 adtt,const RatingLibraryEntry* pRatingEntry,bool bResolveIfDefault) const
{
   // returns < 0 if needs to be computed from rating library entry
   Float64 gLL = m_Rating.gLL[ls];
   if ( gLL < 0 && bResolveIfDefault )
   {
      pgsTypes::LoadRatingType ratingType = ::RatingTypeFromLimitState(ls);
      if ( pRatingEntry->GetSpecificationVersion() < WBFL::LRFD::MBEManager::Edition::SecondEditionWith2013Interims )
      {
         CLiveLoadFactorModel model;
         if ( ratingType == pgsTypes::lrPermit_Routine )
         {
            model = pRatingEntry->GetLiveLoadFactorModel(pgsTypes::lrPermit_Routine);
         }
         else if ( ratingType == pgsTypes::lrPermit_Special )
         {
            model = pRatingEntry->GetLiveLoadFactorModel( GetSpecialPermitType() );
         }
         else
         {
            model = pRatingEntry->GetLiveLoadFactorModel(ratingType);
         }

         if ( ::IsStrengthLimitState(ls) )
         {
            if ( model.GetLiveLoadFactorType() != pgsTypes::gllBilinearWithWeight )
            {
               gLL = model.GetStrengthLiveLoadFactor(adtt,0);
            }

            // gLL will be < 0 if gLL is a function of axle weight and load combination poi
         }
         else
         {
            gLL = model.GetServiceLiveLoadFactor(adtt);
         }
      }
      else
      {
         CLiveLoadFactorModel2 model;
         if ( ratingType == pgsTypes::lrPermit_Routine )
         {
            model = pRatingEntry->GetLiveLoadFactorModel2(pgsTypes::lrPermit_Routine);
         }
         else if ( ratingType == pgsTypes::lrPermit_Special )
         {
            model = pRatingEntry->GetLiveLoadFactorModel2( specialPermitType );
         }
         else
         {
            model = pRatingEntry->GetLiveLoadFactorModel2(ratingType);
         }

         if ( ::IsStrengthLimitState(ls) )
         {
            if ( model.GetLiveLoadFactorType() != pgsTypes::gllBilinearWithWeight )
            {
               gLL = model.GetStrengthLiveLoadFactor(adtt,0);
            }

            // gLL will be < 0 if gLL is a function of axle weight and load combination poi
         }
         else
         {
            gLL = model.GetServiceLiveLoadFactor(adtt);
         }
      }
   }

   return gLL; // this will return < 0 if gLL is a function of axle weight and load combination poi
}

void CProjectAgentImp::SetAllowableTensionCoefficient(pgsTypes::LoadRatingType ratingType,Float64 t,bool bLimitStress,Float64 fmax)
{
   m_Check.EnumIndex(ratingType, pgsTypes::lrLoadRatingTypeCount, _T("load rating type"));
   m_Check.NotNegative(t, _T("tension stress coefficient"));
   m_Check.Number(fmax, _T("limiting tension stress"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set allowable tension coefficient"));

   TensionStressParams params(t, bLimitStress, fmax);
   if(m_Rating.AllowableTensileStress[ratingType] != params)
   {
      m_Rating.AllowableTensileStress[ratingType] = params;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAllowableTensionCoefficient(pgsTypes::LoadRatingType ratingType,bool* pbLimitStress,Float64* pfmax) const
{
   *pbLimitStress = m_Rating.AllowableTensileStress[ratingType].bLimitStress;
   *pfmax = m_Rating.AllowableTensileStress[ratingType].fMax;
   return m_Rating.AllowableTensileStress[ratingType].coefficient;
}

void CProjectAgentImp::RateForStress(pgsTypes::LoadRatingType ratingType,bool bRateForStress)
{
   m_Check.EnumIndex(ratingType, pgsTypes::lrLoadRatingTypeCount, _T("load rating type"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Rate for stress"));

   if ( m_Rating.bRateForStress[ratingType] != bRateForStress )
   {
      m_Rating.bRateForStress[ratingType] = bRateForStress;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

bool CProjectAgentImp::RateForStress(pgsTypes::LoadRatingType ratingType) const
{
   return m_Rating.bRateForStress[ratingType];
}

void CProjectAgentImp::RateForShear(pgsTypes::LoadRatingType ratingType,bool bRateForShear)
{
   m_Check.EnumIndex(ratingType, pgsTypes::lrLoadRatingTypeCount, _T("load rating type"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Rate for shear"));

   if ( m_Rating.bRateForShear[ratingType] != bRateForShear )
   {
      m_Rating.bRateForShear[ratingType] = bRateForShear;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

bool CProjectAgentImp::RateForShear(pgsTypes::LoadRatingType ratingType) const
{
   return m_Rating.bRateForShear[ratingType];
}

void CProjectAgentImp::ExcludeLegalLoadLaneLoading(bool bExclude)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Exclude legal load lane loading"));

   if ( m_Rating.bExcludeLegalLoadLaneLoading != bExclude )
   {
      m_Rating.bExcludeLegalLoadLaneLoading = bExclude;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

bool CProjectAgentImp::ExcludeLegalLoadLaneLoading() const
{
   return m_Rating.bExcludeLegalLoadLaneLoading;
}

void CProjectAgentImp::CheckYieldStress(pgsTypes::LoadRatingType ratingType,bool bCheckYieldStress)
{
   m_Check.EnumIndex(ratingType, pgsTypes::lrLoadRatingTypeCount, _T("load rating type"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Check yield stress"));

   if ( m_Rating.bCheckYieldStress[ratingType] != bCheckYieldStress )
   {
      m_Rating.bCheckYieldStress[ratingType] = bCheckYieldStress;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

bool CProjectAgentImp::CheckYieldStress(pgsTypes::LoadRatingType ratingType) const
{
   return m_Rating.bCheckYieldStress[ratingType];
}

void CProjectAgentImp::SetYieldStressLimitCoefficient(Float64 x)
{
   m_Check.Positive(x, _T("yield stress limit coefficient"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set yield stress limit coefficient"));

   if ( !IsEqual(x,m_Rating.AllowableYieldStressCoefficient) )
   {
      m_Rating.AllowableYieldStressCoefficient = x;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetYieldStressLimitCoefficient() const
{
   return m_Rating.AllowableYieldStressCoefficient;
}

void CProjectAgentImp::SetSpecialPermitType(pgsTypes::SpecialPermitType type)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set special permit type"));

   if ( type != m_Rating.SpecialPermitType )
   {
      m_Rating.SpecialPermitType = type;
      RatingSpecificationChanged(true);
   }

   edit.Commit();
}

pgsTypes::SpecialPermitType CProjectAgentImp::GetSpecialPermitType() const
{
   return m_Rating.SpecialPermitType;
}

Float64 CProjectAgentImp::GetStrengthLiveLoadFactor(pgsTypes::LoadRatingType ratingType,AxleConfiguration& axleConfig) const
{
   ATLASSERT(::IsPermitRatingType(ratingType));

#if defined _DEBUG
   pgsTypes::LimitState ls = ::GetStrengthLimitStateType(ratingType);
   ATLASSERT( GetLiveLoadFactor(ls,true) < 0 );
#endif

   Float64 sum_axle_weight = 0; // sum of axle weights on the bridge
   Float64 firstAxleLocation = -1;
   Float64 lastAxleLocation = 0;
   for (const auto& axle_placement : axleConfig)
   {
      sum_axle_weight += axle_placement.Weight;

      if ( !IsZero(axle_placement.Weight) )
      {
         if ( firstAxleLocation < 0 )
         {
            firstAxleLocation = axle_placement.Location;
         }

         lastAxleLocation = axle_placement.Location;
      }
   }
   
   Float64 AL = fabs(firstAxleLocation - lastAxleLocation); // front axle to rear axle length (for axles on the bridge)

   Float64 gLL = 0;
   const RatingLibraryEntry* pRatingEntry = GetRatingEntry( GetRatingSpecification().c_str() );
   if ( pRatingEntry->GetSpecificationVersion() < WBFL::LRFD::MBEManager::Edition::SecondEditionWith2013Interims )
   {
      CLiveLoadFactorModel model;
      if ( ratingType == pgsTypes::lrPermit_Special )
      {
         model = pRatingEntry->GetLiveLoadFactorModel(GetSpecialPermitType());
      }
      else
      {
         model = pRatingEntry->GetLiveLoadFactorModel(ratingType);
      }

      gLL = model.GetStrengthLiveLoadFactor(GetADTT(),sum_axle_weight);
   }
   else
   {
      Float64 GVW = sum_axle_weight;
      Float64 PermitWeightRatio = IsZero(AL) ? 0 : GVW/AL;
      CLiveLoadFactorModel2 model;
      if ( ratingType == pgsTypes::lrPermit_Special )
      {
         model = pRatingEntry->GetLiveLoadFactorModel2(GetSpecialPermitType());
      }
      else
      {
         model = pRatingEntry->GetLiveLoadFactorModel2(ratingType);
      }

      gLL = model.GetStrengthLiveLoadFactor(GetADTT(),PermitWeightRatio);
   }

   return gLL;
}

Float64 CProjectAgentImp::GetServiceLiveLoadFactor(pgsTypes::LoadRatingType ratingType) const
{
   ATLASSERT(::IsPermitRatingType(ratingType));

#if defined _DEBUG
   pgsTypes::LimitState ls = ::GetStrengthLimitStateType(ratingType);
   ATLASSERT( GetLiveLoadFactor(ls,true) < 0 );
#endif

   Float64 gLL = 0;
   const RatingLibraryEntry* pRatingEntry = GetRatingEntry( GetRatingSpecification().c_str() );
   if ( pRatingEntry->GetSpecificationVersion() < WBFL::LRFD::MBEManager::Edition::SecondEditionWith2013Interims )
   {
      CLiveLoadFactorModel model;
      if ( ratingType == pgsTypes::lrPermit_Special )
      {
         model = pRatingEntry->GetLiveLoadFactorModel(GetSpecialPermitType());
      }
      else
      {
         model = pRatingEntry->GetLiveLoadFactorModel(ratingType);
      }

      gLL = model.GetServiceLiveLoadFactor(GetADTT());
   }
   else
   {
      CLiveLoadFactorModel2 model;
      if ( ratingType == pgsTypes::lrPermit_Special )
      {
         model = pRatingEntry->GetLiveLoadFactorModel2(GetSpecialPermitType());
      }
      else
      {
         model = pRatingEntry->GetLiveLoadFactorModel2(ratingType);
      }

      gLL = model.GetServiceLiveLoadFactor(GetADTT());
   }

   return gLL;
}

Float64 CProjectAgentImp::GetReactionStrengthLiveLoadFactor(PierIndexType pierIdx,GirderIndexType gdrIdx,pgsTypes::LoadRatingType ratingType,VehicleIndexType vehicleIdx) const
{
   pgsTypes::LimitState ls = ::GetStrengthLimitStateType(ratingType);
   Float64 gLL = GetLiveLoadFactor(ls,true);
   if ( gLL < 0 )
   {
      gLL = GetServiceLiveLoadFactor(ratingType);
   }
   return gLL;
}

Float64 CProjectAgentImp::GetReactionServiceLiveLoadFactor(PierIndexType pierIdx,GirderIndexType gdrIdx,pgsTypes::LoadRatingType ratingType,VehicleIndexType vehicleIdx) const
{
   pgsTypes::LimitState ls = ::GetServiceLimitStateType(ratingType);
   Float64 gLL = GetLiveLoadFactor(ls,true);
   if ( gLL < 0 )
   {
      GET_IFACE(IIntervals,pIntervals);
      IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();

      pgsTypes::LiveLoadType llType = ::GetLiveLoadType(ratingType);

      GET_IFACE(IProductForces,pProductForces);
      pgsTypes::BridgeAnalysisType bat = pProductForces->GetBridgeAnalysisType(pgsTypes::Maximize);

      GET_IFACE(IReactions,pReactions);

      GroupIndexType grpIdx;
      if ( pierIdx == 0 )
      {
         grpIdx = 0;
      }
      else if ( pierIdx == m_BridgeDescription.GetPierCount()-1 )
      {
         grpIdx = m_BridgeDescription.GetGirderGroupCount() - 1;
      }
      else
      {
         grpIdx = m_BridgeDescription.GetPier(pierIdx)->GetGirderGroup(pgsTypes::Ahead)->GetIndex();
      }
      CGirderKey girderKey(grpIdx,gdrIdx);

      REACTION Rmin, Rmax;
      AxleConfiguration minAxleConfig, maxAxleConfig;
      if ( vehicleIdx == INVALID_INDEX )
      {
         IndexType minVehicleIdx, maxVehicleIdx;
         pReactions->GetLiveLoadReaction(liveLoadIntervalIdx,llType,pierIdx,girderKey,bat,true/*include impact*/,pgsTypes::fetFy, &Rmin,&Rmax,&minVehicleIdx,&maxVehicleIdx);
         
         REACTION rmin,rmax;
         pReactions->GetVehicularLiveLoadReaction(liveLoadIntervalIdx,llType,maxVehicleIdx,pierIdx,girderKey,bat,true/*include impact*/,&rmin,&rmax,nullptr,&maxAxleConfig);
         ATLASSERT(Rmax == rmax);
      }
      else
      {
         pReactions->GetVehicularLiveLoadReaction(liveLoadIntervalIdx,llType,vehicleIdx,pierIdx,girderKey,bat,true/*include impact*/,&Rmin,&Rmax,&minAxleConfig,&maxAxleConfig);
      }

      gLL = GetStrengthLiveLoadFactor(ratingType,maxAxleConfig);
   }
   return gLL;
}

////////////////////////////////////////////////////////////////////////
// ISpecification Methods
//
std::_tstring CProjectAgentImp::GetSpecification() const
{
   return m_Specification.Name;
}

void CProjectAgentImp::SetSpecification(const std::_tstring& spec)
{
   m_Check.SpecificationEntry(spec);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set specification"));

   if ( m_Specification.Name != spec )
   {
      bool oldSpecTimeStepMethod = m_Specification.pEntry->GetPrestressLossCriteria().LossMethod == PrestressLossCriteria::LossMethodType::TIME_STEP ? true : false;
      
      InitSpecification(spec);
      
      bool newSpecTimeStepMethod = m_Specification.pEntry->GetPrestressLossCriteria().LossMethod == PrestressLossCriteria::LossMethodType::TIME_STEP ? true : false;

      if ( oldSpecTimeStepMethod == false && newSpecTimeStepMethod == true )
      {
         // must do this before calling SpecificationChanged
         UpdateTimeDependentMaterials();
      }
      
      SpecificationChanged(true);
   }

   edit.Commit();
}

void CProjectAgentImp::GetTrafficBarrierDistribution(GirderIndexType* pNGirders,pgsTypes::TrafficBarrierDistribution* pDistType) const
{
   const auto& dead_load_distribution_criteria = m_Specification.pEntry->GetDeadLoadDistributionCriteria();
   *pNGirders = dead_load_distribution_criteria.MaxGirdersTrafficBarrier;
   *pDistType = dead_load_distribution_criteria.TrafficBarrierDistribution;
}

pgsTypes::OverlayLoadDistributionType CProjectAgentImp::GetOverlayLoadDistributionType() const
{
   const auto& dead_load_distribution_criteria = m_Specification.pEntry->GetDeadLoadDistributionCriteria();
   return dead_load_distribution_criteria.OverlayDistribution;
}

pgsTypes::HaunchLoadComputationType CProjectAgentImp::GetHaunchLoadComputationType() const
{
   GET_IFACE(IBridge,pBridge);

   if(pBridge->GetHaunchInputDepthType() == pgsTypes::hidACamber)
   {
      if (!IsAssumedExcessCamberForLoad())
      {
         return pgsTypes::hlcZeroCamber;
      }
      else
      {
         const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
         return haunch_criteria.HaunchLoadComputationType;
      }
   }
   else
   {
      // Direct input
      const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
      return haunch_criteria.HaunchLoadComputationType;
   }
}

Float64 CProjectAgentImp::GetCamberTolerance() const
{
   const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
   ATLASSERT(haunch_criteria.HaunchLoadComputationType == pgsTypes::hlcDetailedAnalysis);
   return haunch_criteria.HaunchLoadCamberTolerance;
}

Float64 CProjectAgentImp::GetHaunchLoadCamberFactor() const
{
   const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
   ATLASSERT( haunch_criteria.HaunchLoadComputationType == pgsTypes::hlcDetailedAnalysis);
   return haunch_criteria.HaunchLoadCamberFactor;
}

bool CProjectAgentImp::IsAssumedExcessCamberInputEnabled(bool considerDeckType) const
{
   if (IsAssumedExcessCamberForLoad() || IsAssumedExcessCamberForSectProps())
   {
      if (!considerDeckType || m_BridgeDescription.GetDeckDescription()->GetDeckType() != pgsTypes::sdtNone)
      {
         return true;
      }
      else
      {
         return false;
      }
   }
   else
   {
      return false;
   }
}

bool CProjectAgentImp::IsAssumedExcessCamberForLoad() const
{
   GET_IFACE(IBridge,pBridge);
   const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
   return pBridge->GetHaunchInputDepthType()==pgsTypes::hidACamber && haunch_criteria.HaunchLoadComputationType == pgsTypes::hlcDetailedAnalysis;
}

bool CProjectAgentImp::IsAssumedExcessCamberForSectProps() const
{
   GET_IFACE(IDocumentType, pDocType);
   bool bIsSplicedGirder = (pDocType->IsPGSpliceDocument() ? true : false);
   const auto& haunch_criteria = m_Specification.pEntry->GetHaunchCriteria();
   return !bIsSplicedGirder && haunch_criteria.HaunchAnalysisSectionPropertiesType == pgsTypes::hspDetailedDescription;
}

void CProjectAgentImp::GetTaperedSolePlateRequirements(bool* pbCheckTaperedSolePlate, Float64* pTaperedSolePlateThreshold) const
{
   const auto& bearing_criteria = m_Specification.pEntry->GetBearingCriteria();
   *pbCheckTaperedSolePlate = bearing_criteria.bAlertTaperedSolePlateRequirement;
   *pTaperedSolePlateThreshold = bearing_criteria.TaperedSolePlateInclinationThreshold;
}

void CProjectAgentImp::GetBearingCheckRequirements() const
{
    const auto& bearing_criteria = m_Specification.pEntry->GetBearingCriteria();
    // placeholder so spec check reports and bearing objects can have access to bearing criteria
}

ISpecification::PrincipalWebStressCheckType CProjectAgentImp::GetPrincipalWebStressCheckType(const CSegmentKey& segmentKey) const
{
   const auto& principal_tension_stress_criteria = m_Specification.pEntry->GetPrincipalTensionStressCriteria();

   // spliced girder files always analyze principal web stress
   GET_IFACE(IDocumentType, pDocType);
   bool bIsSplicedGirder = (pDocType->IsPGSpliceDocument() ? true : false);
   if (bIsSplicedGirder)
   {
      return principal_tension_stress_criteria.Method == pgsTypes::ptsmLRFD ? pwcAASHTOMethod : pwcNCHRPTimeStepMethod;
   }
   else
   {
      // PGSuper models depend in concrete strength
      GET_IFACE(IMaterials,pMaterials);
      Float64 concStrength;
      if (segmentKey.groupIndex == INVALID_INDEX || segmentKey.girderIndex == INVALID_INDEX || segmentKey.segmentIndex == INVALID_INDEX)
      {
         // Get max f'c for entire bridge
         Float64 maxFc = 0;
         GET_IFACE(IBridge,pBridge);
         GroupIndexType nGroups = pBridge->GetGirderGroupCount();
         for (GroupIndexType iGroup = 0; iGroup < nGroups; iGroup++)
         {
            GirderIndexType nGirders = pBridge->GetGirderCount(iGroup);
            for (GirderIndexType iGirder = 0; iGirder < nGirders; iGirder++)
            {
               SegmentIndexType nSegments = pBridge->GetSegmentCount(iGroup, iGirder);
               for (SegmentIndexType iSegment = 0; iSegment < nSegments; iSegment++)
               {
                  Float64 fc = pMaterials->GetSegmentFc28(CSegmentKey(iGroup, iGirder, iSegment));
                  maxFc = max(fc, maxFc);
               }
            }
         }

         concStrength = maxFc;
      }
      else
      {
         concStrength = pMaterials->GetSegmentFc28(segmentKey);
      }

      if (concStrength < principal_tension_stress_criteria.FcThreshold && principal_tension_stress_criteria.FcThreshold != -1) // -1 means applicable to all
      {
         return ISpecification::pwcNotApplicable;
      }
      else
      {
         if (principal_tension_stress_criteria.Method == pgsTypes::ptsmLRFD)
         {
            return pwcAASHTOMethod;
         }
         else
         {
            GET_IFACE(ILossParameters, pLossParams);
            if (pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP)
            {
               return pwcNCHRPTimeStepMethod;
            }
            else
            {
               return pwcNCHRPMethod;
            }
         }
      }
   }

}

WBFL::LRFD::BDSManager::Edition CProjectAgentImp::GetSpecificationType() const
{
   return m_Specification.pEntry->GetSpecificationCriteria().GetEdition();
}

Uint16 CProjectAgentImp::GetMomentCapacityMethod() const
{
   return m_Specification.pEntry->GetMomentCapacityCriteria().OverReinforcedMomentCapacity == 0 ? LRFD_METHOD : WSDOT_METHOD;
}

void CProjectAgentImp::SetAnalysisType(pgsTypes::AnalysisType analysisType)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set analysis type"));

   if ( m_Specification.AnalysisType != analysisType )
   {
      m_Specification.AnalysisType = analysisType;
      Fire_AnalysisTypeChanged();
   }

   edit.Commit();
}

pgsTypes::AnalysisType CProjectAgentImp::GetAnalysisType() const
{
   return m_Specification.AnalysisType;
}

const SlabOffsetCriteria& CProjectAgentImp::GetSlabOffsetCriteria() const
{
   return m_Specification.pEntry->GetSlabOffsetCriteria();
}

bool CProjectAgentImp::DesignSlabHaunch() const
{
   bool bDesign = GetSlabOffsetCriteria().bDesign &&
      m_BridgeDescription.GetHaunchInputDepthType() == pgsTypes::hidACamber && // We don't design if direct haunch input
      IsStructuralDeck(this->m_BridgeDescription.GetDeckDescription()->GetDeckType()) ? true : false;
   return bDesign;
}

const HaulingCriteria& CProjectAgentImp::GetHaulingCriteria() const
{
   GET_IFACE(ILibrary, pLibrary);
   return pLibrary->GetSpecEntry(GetSpecification().c_str())->GetHaulingCriteria();
}

std::vector<arDesignOptions> CProjectAgentImp::GetDesignOptions(const CGirderKey& girderKey) const
{
   const CSplicedGirderData* pGirder = GetGirder(girderKey);
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();

   std::vector<arDesignOptions> options;

   GET_IFACE(ILibrary,pLib);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(m_Specification.Name.c_str());

   const auto& lifting_criteria = pSpecEntry->GetLiftingCriteria();
   const auto& harped_strand_design_criteria = pSpecEntry->GetHarpedStrandDesignCriteria();

   // For each girder we can have multiple design strategies
   IndexType nStrategies = pGirderEntry->GetNumPrestressDesignStrategies();
   for(IndexType strategyIdx = 0; strategyIdx < nStrategies; strategyIdx++)
   {
      arFlexuralDesignType design_type;
      Float64 fc_max, fci_max;
      pGirderEntry->GetPrestressDesignStrategy(strategyIdx, &design_type, &fci_max, &fc_max);

      arDesignOptions option;

      option.doDesignForFlexure = design_type;
      option.maxFci = fci_max;
      option.maxFc  = fc_max;

      option.doDesignSlabOffset = pSpecEntry->GetSlabOffsetCriteria().bDesign ? sodDesignHaunch : sodPreserveHaunch; // option same as in 2.9x versions
      option.doDesignHauling = pSpecEntry->GetHaulingCriteria().bDesign;
      option.doDesignLifting = lifting_criteria.bDesign;

      if (option.doDesignForFlexure == dtDesignForHarping)
      {
         const auto& hold_down_criteria = pSpecEntry->GetHoldDownCriteria();
         option.doDesignHoldDown = hold_down_criteria.bDesign;

         const auto& strand_slope_criteria = pSpecEntry->GetStrandSlopeCriteria();
         option.doDesignSlope =  strand_slope_criteria.bDesign;
      }
      else
      {
         option.doDesignHoldDown = false;
         option.doDesignSlope    = false;
      }

      option.doForceHarpedStrandsStraight = option.doDesignForFlexure  != dtDesignForHarping;

      if (!option.doForceHarpedStrandsStraight)
      {
         // Harping uses spec order (until design algorithm is changed to work for other option)
         option.doStrandFillType = harped_strand_design_criteria.StrandFillType;
      }
      else if (option.doDesignForFlexure == dtDesignFullyBondedRaised ||
               option.doDesignForFlexure == dtDesignForDebondingRaised)
      {
         // Raised strand designs use direct fill
         option.doStrandFillType = ftDirectFill;
      }
      else
      {
         // For other straight designs we always fill using grid order 
         option.doStrandFillType = ftGridOrder;
      }

      options.push_back(option);
   }

   ATLASSERT(!options.empty());

   return options;
}
////////////////////////////////////////////////////////////////////////
// ILibraryNames Methods
//
void CProjectAgentImp::EnumGdrConnectionNames( std::vector<std::_tstring>* pNames ) const
{
   const ConnectionLibrary& prj_lib = m_pLibMgr->GetConnectionLibrary();
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumGirderNames( std::vector<std::_tstring>* pNames ) const
{
   const GirderLibrary& prj_lib = m_pLibMgr->GetGirderLibrary();
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumGirderNames( LPCTSTR strGirderFamily, std::vector<std::_tstring>* pNames ) const
{
   const GirderLibrary& prj_lib = m_pLibMgr->GetGirderLibrary();
   pNames->clear();

   WBFL::Library::KeyListType keys;
   prj_lib.KeyList(keys);

   for(const auto& key : keys)
   {
      const WBFL::Library::LibraryEntry* pEntry = prj_lib.FindEntry( key.c_str() );
      auto pGirderEntry = (GirderLibraryEntry*)pEntry;

      std::_tstring strFamilyName = pGirderEntry->GetGirderFamilyName();

      if ( strFamilyName == strGirderFamily )
      {
         pNames->push_back( pGirderEntry->GetName() );
      }
   }
}

void CProjectAgentImp::EnumConcreteNames( std::vector<std::_tstring>* pNames ) const
{
   const ConcreteLibrary& prj_lib = m_pLibMgr->GetConcreteLibrary();
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumDiaphragmNames( std::vector<std::_tstring>* pNames ) const
{
   const DiaphragmLayoutLibrary& prj_lib = m_pLibMgr->GetDiaphragmLayoutLibrary();
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumTrafficBarrierNames( std::vector<std::_tstring>* pNames ) const
{
   const TrafficBarrierLibrary& prj_lib = m_pLibMgr->GetTrafficBarrierLibrary();
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumSpecNames( std::vector<std::_tstring>* pNames) const
{
   const SpecLibrary& prj_lib = *(m_pLibMgr->GetSpecLibrary());
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumRatingCriteriaNames( std::vector<std::_tstring>* pNames) const
{
   const RatingLibrary& prj_lib = *(m_pLibMgr->GetRatingLibrary());
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumLiveLoadNames( std::vector<std::_tstring>* pNames) const
{
   const LiveLoadLibrary& prj_lib = *(m_pLibMgr->GetLiveLoadLibrary());
   psglibCreateLibNameEnum( pNames, prj_lib);

   std::vector<std::_tstring>::const_iterator iter(m_LiveLoads.ReservedLiveLoads.begin());
   for ( ; iter != m_LiveLoads.ReservedLiveLoads.end(); iter++ )
   {
      pNames->insert(pNames->begin(),*iter);
   }
}

void CProjectAgentImp::EnumDuctNames( std::vector<std::_tstring>* pNames ) const
{
   const DuctLibrary& prj_lib = *(m_pLibMgr->GetDuctLibrary());
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumHaulTruckNames( std::vector<std::_tstring>* pNames) const
{
   const HaulTruckLibrary& prj_lib = *(m_pLibMgr->GetHaulTruckLibrary());
   psglibCreateLibNameEnum( pNames, prj_lib);
}

void CProjectAgentImp::EnumGirderFamilyNames( std::vector<std::_tstring>* pNames ) const
{
   USES_CONVERSION;
   if ( m_GirderFamilyNames.size() == 0 )
   {
      std::vector<CString> names = PGS::Library::BeamFamilyManager::GetBeamFamilyNames();
      std::vector<CString>::iterator iter(names.begin());
      std::vector<CString>::iterator iterEnd(names.end());
      for ( ; iter != iterEnd; iter++ )
      {
         m_GirderFamilyNames.push_back( std::_tstring(*iter) );
      }
   }

   pNames->clear();
   pNames->insert(pNames->begin(),m_GirderFamilyNames.begin(),m_GirderFamilyNames.end());
}

std::shared_ptr<PGS::Beams::BeamFactory> CProjectAgentImp::GetBeamFactory(const std::_tstring& strBeamFamily,const std::_tstring& strBeamName)
{
   std::vector<std::_tstring> strBeamNames;
   EnumGirderNames(strBeamFamily.c_str(),&strBeamNames);

   ATLASSERT( strBeamNames.size() != 0 );

   std::vector<std::_tstring>::iterator found = std::find(strBeamNames.begin(),strBeamNames.end(),strBeamName);
   if ( found == strBeamNames.end() )
   {
      ATLASSERT(false); // beam not found
      return nullptr;
   }

   const GirderLibraryEntry* pGdrEntry = GetGirderEntry( (*found).c_str() );

   return pGdrEntry->GetBeamFactory();
}

////////////////////////////////////////////////////////////////////////
// ILibrary methods
//
void CProjectAgentImp::SetLibraryManager(psgLibraryManager* pNewLibMgr)
{
   ATLASSERT(pNewLibMgr!=0);
   m_pLibMgr = pNewLibMgr;

   // The spec libraries must always be set so use the first one listed as
   // the default
   SpecLibrary* pSpecLib = GetSpecLibrary();
   if ( pSpecLib )
   {
      WBFL::Library::KeyListType keys;
      pSpecLib->KeyList(keys);

      if ( 0 < keys.size() )
      {
         InitSpecification(keys.front());
         SpecificationChanged(false);
      }
   }

   RatingLibrary* pRatingLib = GetRatingLibrary();
   if ( pRatingLib )
   {
      WBFL::Library::KeyListType keys;
      pRatingLib->KeyList(keys);

      if ( 0 < keys.size() )
      {
         InitRatingSpecification(keys.front());
         RatingSpecificationChanged(false);
      }
   }
}

psgLibraryManager* CProjectAgentImp::GetLibraryManager()
{
   return m_pLibMgr;
}

const psgLibraryManager* CProjectAgentImp::GetLibraryManager() const
{
   return m_pLibMgr;
}

const ConnectionLibraryEntry* CProjectAgentImp::GetConnectionEntry(LPCTSTR lpszName ) const
{
   const ConnectionLibraryEntry* pEntry;
   const ConnectionLibrary& prj_lib = m_pLibMgr->GetConnectionLibrary();
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const GirderLibraryEntry* CProjectAgentImp::GetGirderEntry( LPCTSTR lpszName ) const
{
   const GirderLibraryEntry* pEntry;
   const GirderLibrary& prj_lib = m_pLibMgr->GetGirderLibrary();
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const ConcreteLibraryEntry* CProjectAgentImp::GetConcreteEntry( LPCTSTR lpszName ) const
{
   const ConcreteLibraryEntry* pEntry;
   const ConcreteLibrary& prj_lib = m_pLibMgr->GetConcreteLibrary();
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const DiaphragmLayoutEntry* CProjectAgentImp::GetDiaphragmEntry( LPCTSTR lpszName ) const
{
   const DiaphragmLayoutEntry* pEntry;
   const DiaphragmLayoutLibrary& prj_lib = m_pLibMgr->GetDiaphragmLayoutLibrary();
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const TrafficBarrierEntry* CProjectAgentImp::GetTrafficBarrierEntry( LPCTSTR lpszName ) const
{
   const TrafficBarrierEntry* pEntry;
   const TrafficBarrierLibrary& prj_lib = m_pLibMgr->GetTrafficBarrierLibrary();
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const SpecLibraryEntry* CProjectAgentImp::GetSpecEntry( LPCTSTR lpszName ) const
{
   const SpecLibraryEntry* pEntry;
   const SpecLibrary& prj_lib = *(m_pLibMgr->GetSpecLibrary());
   pEntry = prj_lib.LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

LiveLoadLibrary*        CProjectAgentImp::GetLiveLoadLibrary()
{
   return m_pLibMgr->GetLiveLoadLibrary();
}

ConcreteLibrary&        CProjectAgentImp::GetConcreteLibrary()
{
   return m_pLibMgr->GetConcreteLibrary();
}

ConnectionLibrary&      CProjectAgentImp::GetConnectionLibrary()
{
   return m_pLibMgr->GetConnectionLibrary();
}

GirderLibrary&          CProjectAgentImp::GetGirderLibrary()
{
   return m_pLibMgr->GetGirderLibrary();
}

DiaphragmLayoutLibrary& CProjectAgentImp::GetDiaphragmLayoutLibrary()
{
   return m_pLibMgr->GetDiaphragmLayoutLibrary();
}

TrafficBarrierLibrary&  CProjectAgentImp::GetTrafficBarrierLibrary()
{
   return m_pLibMgr->GetTrafficBarrierLibrary();
}

SpecLibrary* CProjectAgentImp::GetSpecLibrary()
{
   return m_pLibMgr->GetSpecLibrary();
}

DuctLibrary* CProjectAgentImp::GetDuctLibrary()
{
   return m_pLibMgr->GetDuctLibrary();
}

HaulTruckLibrary* CProjectAgentImp::GetHaulTruckLibrary()
{
   return m_pLibMgr->GetHaulTruckLibrary();
}

RatingLibrary* CProjectAgentImp::GetRatingLibrary()
{
   return m_pLibMgr->GetRatingLibrary();
}

const RatingLibrary* CProjectAgentImp::GetRatingLibrary() const
{
   return m_pLibMgr->GetRatingLibrary();
}

std::vector<WBFL::Library::EntryUsageRecord> CProjectAgentImp::GetLibraryUsageRecords() const
{
   return m_pLibMgr->GetInUseLibraryEntries();
}

void CProjectAgentImp::GetMasterLibraryInfo(std::_tstring& strServer, std::_tstring& strConfiguration, std::_tstring& strMasterLib,std::chrono::system_clock::time_point& time) const
{
   m_pLibMgr->GetMasterLibraryInfo(strServer,strConfiguration,strMasterLib);
   time = m_pLibMgr->GetTimeStamp();
}

const LiveLoadLibraryEntry* CProjectAgentImp::GetLiveLoadEntry( LPCTSTR lpszName ) const
{
   const LiveLoadLibraryEntry* pEntry;
   const LiveLoadLibrary* prj_lib = m_pLibMgr->GetLiveLoadLibrary();
   pEntry = prj_lib->LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const RatingLibraryEntry* CProjectAgentImp::GetRatingEntry( LPCTSTR lpszName ) const
{
   const RatingLibraryEntry* pEntry;
   const RatingLibrary* prj_lib = m_pLibMgr->GetRatingLibrary();
   pEntry = prj_lib->LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const DuctLibraryEntry* CProjectAgentImp::GetDuctEntry( LPCTSTR lpszName ) const
{
   const DuctLibraryEntry* pEntry;
   const DuctLibrary* prj_lib = m_pLibMgr->GetDuctLibrary();
   pEntry = prj_lib->LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

const HaulTruckLibraryEntry* CProjectAgentImp::GetHaulTruckEntry(LPCTSTR lpszName) const
{
   const HaulTruckLibraryEntry* pEntry;
   const HaulTruckLibrary* prj_lib = m_pLibMgr->GetHaulTruckLibrary();
   pEntry = prj_lib->LookupEntry( lpszName );

   if (pEntry!=0)
   {
      pEntry->Release();
   }

   return pEntry;
}

////////////////////////////////////////////////////////////////////////
// ILoadModifiers
//
void CProjectAgentImp::SetDuctilityFactor(ILoadModifiers::Level level,Float64 value)
{
   m_Check.Positive(value, _T("load modifier"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set ductility factor"));

   if ( level != m_LoadModifiers.DuctilityLevel || !IsEqual(m_LoadModifiers.DuctilityFactor,value) )
   {
      m_LoadModifiers.DuctilityLevel = level;
      m_LoadModifiers.DuctilityFactor = value;
      Fire_LoadModifiersChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetImportanceFactor(ILoadModifiers::Level level,Float64 value)
{
   m_Check.Positive(value, _T("load modifier"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set importance factor"));

   if ( level != m_LoadModifiers.ImportanceLevel || !IsEqual(m_LoadModifiers.ImportanceFactor,value) )
   {
      m_LoadModifiers.ImportanceLevel = level;
      m_LoadModifiers.ImportanceFactor = value;
      Fire_LoadModifiersChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetRedundancyFactor(ILoadModifiers::Level level,Float64 value)
{
   m_Check.Positive(value, _T("load modifier"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set redundancy factor"));

   if ( level != m_LoadModifiers.RedundancyLevel || !IsEqual(m_LoadModifiers.RedundancyFactor,value) )
   {
      m_LoadModifiers.RedundancyLevel = level;
      m_LoadModifiers.RedundancyFactor = value;
      Fire_LoadModifiersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetDuctilityFactor() const
{
   return m_LoadModifiers.DuctilityFactor;
}

Float64 CProjectAgentImp::GetImportanceFactor() const
{
   return m_LoadModifiers.ImportanceFactor;
}

Float64 CProjectAgentImp::GetRedundancyFactor() const
{
   return m_LoadModifiers.RedundancyFactor;
}

ILoadModifiers::Level CProjectAgentImp::GetDuctilityLevel() const
{
   return m_LoadModifiers.DuctilityLevel;
}

ILoadModifiers::Level CProjectAgentImp::GetImportanceLevel() const
{
   return m_LoadModifiers.ImportanceLevel;
}

ILoadModifiers::Level CProjectAgentImp::GetRedundancyLevel() const
{
   return m_LoadModifiers.RedundancyLevel;
}

////////////////////////////////////////////////////////////////////////
// IImportProjectLibrary
void CProjectAgentImp::ImportProjectLibraries(IStructuredLoad* pStrLoad)
{
   GET_IFACE(IEAFNotification, pNotification);
   psglibImportEntries(pStrLoad,m_pLibMgr,pNotification->GetNotificationService());
}

//////////////////////////////////////////////////////////////////
// Events?
void CProjectAgentImp::SpecificationChanged(bool bFireEvent)
{
   UpdateConcreteMaterial();
   UpdateStrandMaterial();
   VerifyRebarGrade();

   if ( m_Specification.pEntry->GetPrestressLossCriteria().LossMethod == PrestressLossCriteria::LossMethodType::TIME_STEP)
   {
      // analysis type must be continuous if the spec is using the time step loss method
      m_Specification.AnalysisType = pgsTypes::Continuous;

      // future overlay is not a valid wearing surface type for time step loss method
      if (m_BridgeDescription.GetDeckDescription()->WearingSurface == pgsTypes::wstFutureOverlay)
      {
         m_BridgeDescription.GetDeckDescription()->WearingSurface = pgsTypes::wstOverlay;
      }
   }

   if ( m_Specification.pEntry->GetPrestressLossCriteria().LossMethod != PrestressLossCriteria::LossMethodType::TIME_STEP )
   {
      // the timeline is based on settings in the project criteria for non-time-step loss methods (using the Creep and Camber timing parameters)
      if (bFireEvent)
      {
         UpdatePrecastGirderBridgeTimelineEvents();
      }
      else
      {
         CreatePrecastGirderBridgeTimelineEvents(); // the project is being loaded
      }
   }

   if ( bFireEvent )
   {
      Fire_SpecificationChanged();
   }
}

void CProjectAgentImp::SpecificationRenamed()
{
   Fire_SpecificationChanged();
}

void CProjectAgentImp::RatingSpecificationChanged(bool bFireEvent)
{
   if ( bFireEvent )
   {
      Fire_RatingSpecificationChanged();
   }
}

/////////////////////////////////////////////////////////////////////////////
// IUserDefinedLoadData
bool CProjectAgentImp::HasUserDC(const CGirderKey& girderKey) const
{
   return HasUserLoad(girderKey,UserLoads::DC);
}

bool CProjectAgentImp::HasUserDW(const CGirderKey& girderKey) const
{
   return HasUserLoad(girderKey,UserLoads::DW);
}

bool CProjectAgentImp::HasUserLLIM(const CGirderKey& girderKey) const
{
   return HasUserLoad(girderKey,UserLoads::LL_IM);
}

IndexType CProjectAgentImp::GetPointLoadCount() const
{
   return m_LoadManager.GetPointLoadCount();
}

IndexType CProjectAgentImp::AddPointLoad(EventIDType eventID,const CPointLoadData& pld)
{
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Add point load"));

   IndexType idx = m_LoadManager.AddPointLoad(eventID,pld);
   FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_ADDED);

   edit.Commit();
   return idx;
}

const CPointLoadData* CProjectAgentImp::GetPointLoad(IndexType idx) const
{
   return m_LoadManager.GetPointLoad(idx);
}

const CPointLoadData* CProjectAgentImp::FindPointLoad(LoadIDType loadID) const
{
   return m_LoadManager.FindPointLoad(loadID);
}

EventIndexType CProjectAgentImp::GetPointLoadEventIndex(LoadIDType loadID) const
{
   return m_LoadManager.GetPointLoadEventIndex(loadID);
}

EventIDType CProjectAgentImp::GetPointLoadEventID(LoadIDType loadID) const
{
   return m_LoadManager.GetPointLoadEventID(loadID);
}

void CProjectAgentImp::UpdatePointLoad(IndexType idx, EventIDType eventID,const CPointLoadData& pld)
{
   m_Check.PointLoad(idx);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update point load"));

   bool bMovedGirders;
   CSpanKey prevKey;
   if ( m_LoadManager.UpdatePointLoad(idx,eventID,pld,&bMovedGirders,&prevKey) )
   {
      // must fire a delete event if load is moved to another girder
      if ( bMovedGirders )
      {
         FireContinuityRelatedSpanChange(prevKey,GCH_LOADING_REMOVED);
      }

      FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::UpdatePointLoadByID(LoadIDType loadID, EventIDType eventID, const CPointLoadData& pld)
{
   m_Check.PointLoadID(loadID);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update point load"));

   bool bMovedGirders;
   CSpanKey prevKey;
   if (m_LoadManager.UpdatePointLoadByID(loadID, eventID, pld, &bMovedGirders, &prevKey))
   {
      // must fire a delete event if load is moved to another girder
      if (bMovedGirders)
      {
         FireContinuityRelatedSpanChange(prevKey, GCH_LOADING_REMOVED);
      }

      FireContinuityRelatedSpanChange(pld.m_SpanKey, GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::DeletePointLoad(IndexType idx)
{
   m_Check.PointLoad(idx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete point load"));

   CSpanKey key;
   m_LoadManager.DeletePointLoad(idx,&key);
   FireContinuityRelatedSpanChange(key,GCH_LOADING_REMOVED);

   edit.Commit();
}

void CProjectAgentImp::DeletePointLoadByID(LoadIDType loadID)
{
   m_Check.PointLoadID(loadID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete point load"));

   CSpanKey key;
   m_LoadManager.DeletePointLoadByID(loadID, &key);
   FireContinuityRelatedSpanChange(key, GCH_LOADING_REMOVED);

   edit.Commit();
}

std::vector<CPointLoadData> CProjectAgentImp::GetPointLoads(const CSpanKey& spanKey) const
{
   return m_LoadManager.GetPointLoads(spanKey);
}

IndexType CProjectAgentImp::GetDistributedLoadCount() const
{
   return m_LoadManager.GetDistributedLoadCount();
}

IndexType CProjectAgentImp::AddDistributedLoad(EventIDType eventID,const CDistributedLoadData& pld)
{
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Add distributed load"));

   IndexType idx = m_LoadManager.AddDistributedLoad(eventID,pld);
   FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_ADDED);

   edit.Commit();
   return idx;
}

const CDistributedLoadData* CProjectAgentImp::GetDistributedLoad(IndexType idx) const
{
   return m_LoadManager.GetDistributedLoad(idx);
}

const CDistributedLoadData* CProjectAgentImp::FindDistributedLoad(LoadIDType loadID) const
{
   return m_LoadManager.FindDistributedLoad(loadID);
}

EventIndexType CProjectAgentImp::GetDistributedLoadEventIndex(LoadIDType loadID) const
{
   return m_LoadManager.GetDistributedLoadEventIndex(loadID);
}

EventIDType CProjectAgentImp::GetDistributedLoadEventID(LoadIDType loadID) const
{
   return m_LoadManager.GetDistributedLoadEventID(loadID);
}

void CProjectAgentImp::UpdateDistributedLoad(IndexType idx, EventIDType eventID,const CDistributedLoadData& pld)
{
   m_Check.DistributedLoad(idx);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update distributed load"));

   bool bMovedGirder;
   CSpanKey prevKey;
   if ( m_LoadManager.UpdateDistributedLoad(idx,eventID,pld,&bMovedGirder,&prevKey) )
   {
      if ( bMovedGirder )
      {
         FireContinuityRelatedSpanChange(prevKey,GCH_LOADING_REMOVED);
      }
      FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::UpdateDistributedLoadByID(LoadIDType loadID, EventIDType eventID, const CDistributedLoadData& pld)
{
   m_Check.DistributedLoadID(loadID);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update distributed load"));

   bool bMovedGirder;
   CSpanKey prevKey;
   if (m_LoadManager.UpdateDistributedLoadByID(loadID, eventID, pld, &bMovedGirder, &prevKey))
   {
      if (bMovedGirder)
      {
         FireContinuityRelatedSpanChange(prevKey, GCH_LOADING_REMOVED);
      }
      FireContinuityRelatedSpanChange(pld.m_SpanKey, GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::DeleteDistributedLoad(IndexType idx)
{
   m_Check.DistributedLoad(idx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete distributed load"));

   CSpanKey key;
   m_LoadManager.DeleteDistributedLoad(idx, &key);
   FireContinuityRelatedSpanChange(key, GCH_LOADING_REMOVED);

   edit.Commit();
}

void CProjectAgentImp::DeleteDistributedLoadByID(LoadIDType loadID)
{
   m_Check.DistributedLoadID(loadID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete distributed load"));

   CSpanKey key;
   m_LoadManager.DeleteDistributedLoadByID(loadID, &key);
   FireContinuityRelatedSpanChange(key, GCH_LOADING_REMOVED);

   edit.Commit();
}

std::vector<CDistributedLoadData> CProjectAgentImp::GetDistributedLoads(const CSpanKey& spanKey) const
{
   return m_LoadManager.GetDistributedLoads(spanKey);
}

IndexType CProjectAgentImp::GetMomentLoadCount() const
{
   return m_LoadManager.GetMomentLoadCount();
}

IndexType CProjectAgentImp::AddMomentLoad(EventIDType eventID,const CMomentLoadData& pld)
{
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Add moment load"));

   IndexType idx = m_LoadManager.AddMomentLoad(eventID,pld);
   FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_ADDED);

   edit.Commit();
   return idx;
}

const CMomentLoadData* CProjectAgentImp::GetMomentLoad(IndexType idx) const
{
   return m_LoadManager.GetMomentLoad(idx);
}

const CMomentLoadData* CProjectAgentImp::FindMomentLoad(LoadIDType loadID) const
{
   return m_LoadManager.FindMomentLoad(loadID);
}

EventIndexType CProjectAgentImp::GetMomentLoadEventIndex(LoadIDType loadID) const
{
   return m_LoadManager.GetMomentLoadEventIndex(loadID);
}

EventIDType CProjectAgentImp::GetMomentLoadEventID(LoadIDType loadID) const
{
   return m_LoadManager.GetMomentLoadEventID(loadID);
}

void CProjectAgentImp::UpdateMomentLoad(IndexType idx, EventIDType eventID,const CMomentLoadData& pld)
{
   m_Check.MomentLoad(idx);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update moment load"));

   bool bMovedGirder;
   CSpanKey prevKey;
   if ( m_LoadManager.UpdateMomentLoad(idx,eventID,pld,&bMovedGirder,&prevKey) )
   {
      if ( bMovedGirder )
      {
         FireContinuityRelatedSpanChange(prevKey,GCH_LOADING_REMOVED);
      }
      FireContinuityRelatedSpanChange(pld.m_SpanKey,GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::UpdateMomentLoadByID(LoadIDType loadID, EventIDType eventID, const CMomentLoadData& pld)
{
   m_Check.MomentLoadID(loadID);
   m_Check.EventID(eventID);
   m_Check.LoadPlace(pld.m_SpanKey);
   WBFL::EAF::EditScope edit(m_Edits, _T("Update moment load"));

   bool bMovedGirder;
   CSpanKey prevKey;
   if (m_LoadManager.UpdateMomentLoadByID(loadID, eventID, pld, &bMovedGirder, &prevKey))
   {
      if (bMovedGirder)
      {
         FireContinuityRelatedSpanChange(prevKey, GCH_LOADING_REMOVED);
      }
      FireContinuityRelatedSpanChange(pld.m_SpanKey, GCH_LOADING_CHANGED);
   }

   edit.Commit();
}

void CProjectAgentImp::DeleteMomentLoad(IndexType idx)
{
   m_Check.MomentLoad(idx);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete moment load"));

   CSpanKey key;
   m_LoadManager.DeleteMomentLoad(idx, &key);
   FireContinuityRelatedSpanChange(key, GCH_LOADING_REMOVED);

   edit.Commit();
}

void CProjectAgentImp::DeleteMomentLoadByID(LoadIDType loadID)
{
   m_Check.MomentLoadID(loadID);
   WBFL::EAF::EditScope edit(m_Edits, _T("Delete moment load"));

   CSpanKey key;
   m_LoadManager.DeleteMomentLoadByID(loadID, &key);
   FireContinuityRelatedSpanChange(key, GCH_LOADING_REMOVED);

   edit.Commit();
}

std::vector<CMomentLoadData> CProjectAgentImp::GetMomentLoads(const CSpanKey& spanKey) const
{
   return m_LoadManager.GetMomentLoads(spanKey);
}

void CProjectAgentImp::SetConstructionLoad(Float64 load)
{
   m_Check.Number(load, _T("construction load"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set construction load"));

   if ( !IsEqual(load,m_ConstructionLoad) )
   {
      m_ConstructionLoad = load;
      Fire_ConstructionLoadChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetConstructionLoad() const
{
   return m_ConstructionLoad;
}

////////////////////////////////////////////////////////////////////////
// IEvents
std::shared_ptr<IUIEvents> CProjectAgentImp::GetUIEvents()
{
   // Every edit asks for it, and the broker logs a warning each time an interface isn't found, so it is looked up once
   if (!m_pUIEvents) m_pUIEvents = m_pBroker->FindInterface<IUIEvents>(IID_IUIEvents);
   return m_pUIEvents->lock();
}

void CProjectAgentImp::HoldEvents()
{
   ATLASSERT(0 <= m_EventHoldCount);
   m_EventHoldCount++;


   Fire_OnHoldEvents();

   if (auto pUIEvents = GetUIEvents()) pUIEvents->HoldEvents(true);
}

void CProjectAgentImp::FirePendingEvents()
{
   if ( m_EventHoldCount == 0 )
   {
      return;
   }

   try
   {
      if (m_EventHoldCount == 1)
      {
         m_EventHoldCount--;
         m_bFiringEvents = true;


         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_PROJECTPROPERTIES))
         {
            Fire_ProjectPropertiesChanged();
         }

         //if ( WBFL::System::IsAnySet(m_PendingEvents,EVT_UNITS) )
         //   Fire_UnitsChanged(m_Units);

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_ANALYSISTYPE))
         {
            Fire_AnalysisTypeChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_EXPOSURECONDITION))
         {
            Fire_ExposureConditionChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_CLIMATECONDITION))
         {
             Fire_ClimateConditionChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_RELHUMIDITY))
         {
            Fire_RelHumidityChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_GIRDERFAMILY))
         {
            Fire_BridgeChanged(nullptr);
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_BRIDGE))
         {
            // eliminate duplicates
            m_PendingBridgeChangedHints.erase(std::unique(m_PendingBridgeChangedHints.begin(), m_PendingBridgeChangedHints.end()), m_PendingBridgeChangedHints.end());
            for (auto& hint : m_PendingBridgeChangedHints)
            {
               Fire_BridgeChanged(hint.release()); // deletes it
            }
            m_PendingBridgeChangedHints.clear();
         }

         //
         // pretty much all the event handers do the same thing when the bridge or girder family changes
         // no sence firing two events
         //   if ( WBFL::System::IsAnySet(m_PendingEvents,EVT_GIRDERFAMILY) )
         //      Fire_GirderFamilyChanged();


         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_SPECIFICATION))
         {
            if (m_Edits.IsFiringEvents())
            {
               Fire_SpecificationChanged(); // the edit has updated the data that depends on it
            }
            else
            {
               SpecificationChanged(true);
            }
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_RATING_SPECIFICATION))
         {
            RatingSpecificationChanged(true);
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_LIBRARYCONFLICT))
         {
            Fire_OnLibraryConflictResolved();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_LOADMODIFIER))
         {
            Fire_LoadModifiersChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_CONSTRUCTIONLOAD))
         {
            Fire_ConstructionLoadChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_LIVELOAD))
         {
            Fire_LiveLoadChanged();
         }

         if (WBFL::System::IsAnySet(m_PendingEvents, EVT_LOSSPARAMETERS))
         {
            Fire_OnLossParametersChanged();
         }

         for ( const auto& item : m_PendingEventsHash )
         {
            const CGirderKey& girderKey(item.first);
            Uint32 lHint = item.second;

            Fire_GirderChanged(girderKey, lHint);
         }

         m_PendingEventsHash.clear();
         m_PendingEvents = 0;

         m_bFiringEvents = false;
      }
      else
      {
         m_EventHoldCount--;
      }

      Fire_OnFirePendingEvents();

      if (auto pUIEvents = GetUIEvents()) pUIEvents->FirePendingEvents();
   }
   catch (...) // conformance: the events that are left aren't kept for the next change; the exception goes on unchanged
   {
      m_PendingBridgeChangedHints.clear();
      m_PendingEventsHash.clear();
      m_PendingEvents = 0;

      m_bFiringEvents = false;
      throw;
   }
}

void CProjectAgentImp::CancelPendingEvents()
{
   m_EventHoldCount--;
   if ( m_EventHoldCount <= 0 && !m_bFiringEvents )
   {
      m_EventHoldCount = 0;
      m_PendingBridgeChangedHints.clear();
      m_PendingEventsHash.clear();
      m_PendingEvents = 0;
   }

   Fire_OnCancelPendingEvents();

   if (auto pUIEvents = GetUIEvents()) pUIEvents->CancelPendingEvents();
}

////////////////////////////////////////////////////////////////////////
// ILimits
Float64 CProjectAgentImp::GetMaxSlabFc(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxSlabFc[concType];
}

Float64 CProjectAgentImp::GetMaxSegmentFci(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxSegmentFci[concType];
}

Float64 CProjectAgentImp::GetMaxSegmentFc(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxSegmentFc[concType];
}

Float64 CProjectAgentImp::GetMaxClosureFci(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxClosureFci[concType];
}

Float64 CProjectAgentImp::GetMaxClosureFc(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxClosureFc[concType];
}

Float64 CProjectAgentImp::GetMaxConcreteUnitWeight(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxConcreteUnitWeight[concType];
}

Float64 CProjectAgentImp::GetMaxConcreteAggSize(pgsTypes::ConcreteType concType) const
{
   return m_Specification.pEntry->GetLimitsCriteria().MaxConcreteAggSize[concType];
}

/////////////////////////////////////////////////////////////////////////
// IEventMap
CComBSTR CProjectAgentImp::GetEventName(EventIndexType eventIdx) const
{
   // returns a unique stage name
   CString strName;
   const CTimelineEvent* pTimelineEvent = m_BridgeDescription.GetTimelineManager()->GetEventByIndex(eventIdx);
   strName.Format(_T("Event %d: %s"),LABEL_EVENT(eventIdx),pTimelineEvent->GetDescription());

   return CComBSTR(strName);
}

EventIndexType CProjectAgentImp::GetEventIndex(CComBSTR bstrEvent) const
{
   // decodes the event index out of the event name. event name must be created
   // with GetEventName above

   USES_CONVERSION;
   CString strName(OLE2T(bstrEvent));
   int pos1 = strName.Find(_T("Event "));
   int pos2 = strName.Find(_T(":"));
   EventIndexType eventIdx = (EventIndexType)_ttol(strName.Mid(pos1+6,pos2-pos1)); // 6 is the length of :Event "
   return eventIdx-1;
}

////////////////////////////////////////////////////////////////////////
// ILoadFactors
const CLoadFactors* CProjectAgentImp::GetLoadFactors() const
{
   return &m_LoadFactors;
}

void CProjectAgentImp::SetLoadFactors(const CLoadFactors& loadFactors)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set load factors"));

   if (m_LoadFactors != loadFactors)
   {
      m_LoadFactors = loadFactors;
      Fire_LoadModifiersChanged(); // not exactly the right event, but will cause everything to be re combined
   }

   edit.Commit();
}

// ILiveLoads
bool CProjectAgentImp::IsLiveLoadDefined(pgsTypes::LiveLoadType llType) const
{
   if ( m_LiveLoads.SelectedLiveLoads[llType].empty() )
   {
      return false;
   }

   return true;
}

ILiveLoads::PedestrianLoadApplicationType CProjectAgentImp::GetPedestrianLoadApplication(pgsTypes::LiveLoadType llType) const
{
   if (llType<pgsTypes::lltDesign || llType>pgsTypes::lltFatigue)
   {
      // Rating Live Loads
      return m_Rating.bIncludePedestrianLiveLoad ? ILiveLoads::PedConcurrentWithVehicular : ILiveLoads::PedDontApply;
   }
   else
   {
      return m_LiveLoads.PedestrianLoadApplicationType[llType];
   }
}

void CProjectAgentImp::SetPedestrianLoadApplication(pgsTypes::LiveLoadType llType, PedestrianLoadApplicationType PedLoad)
{
   if (llType<pgsTypes::lltDesign || llType>pgsTypes::lltFatigue)
   {
      // This function is not applicable for Rating Live Loads
      PGS_THROW_INPUT(InvalidValue, _T("The pedestrian load application is only for the design, permit and fatigue live loads."), { {_T("live load type"), (Int32)llType} });
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set pedestrian load application"));

   if (m_LiveLoads.PedestrianLoadApplicationType[llType] != PedLoad)
   {
      m_LiveLoads.PedestrianLoadApplicationType[llType] = PedLoad;
      Fire_LiveLoadChanged();
   }


   edit.Commit();
}

std::vector<std::_tstring> CProjectAgentImp::GetLiveLoadNames(pgsTypes::LiveLoadType llType) const
{
   std::vector<std::_tstring> strNames;
   strNames.reserve(m_LiveLoads.SelectedLiveLoads[llType].size());

   LiveLoadSelectionIterator iter(m_LiveLoads.SelectedLiveLoads[llType].begin());
   LiveLoadSelectionIterator iterEnd(m_LiveLoads.SelectedLiveLoads[llType].end());
   for ( ; iter != iterEnd; iter++ )
   {
      const LiveLoadSelection& lls = *iter;

      strNames.push_back(lls.EntryName);
   }

   return strNames;
}

void CProjectAgentImp::SetLiveLoadNames(pgsTypes::LiveLoadType llType,const std::vector<std::_tstring>& names)
{
   m_Check.EnumIndex(llType, pgsTypes::lltLiveLoadTypeCount, _T("live load type"));
   for (const auto& name : names) if (!IsReservedLiveLoad(name)) m_Check.LiveLoadEntry(name);
   WBFL::EAF::EditScope edit(m_Edits, _T("Set live load names"));

   bool change = false;

   // first see of any data has changed
   if (names.size() == m_LiveLoads.SelectedLiveLoads[llType].size())
   {
      for (const auto& selection : m_LiveLoads.SelectedLiveLoads[llType])
      {
         std::vector<std::_tstring>::const_iterator its = std::find(names.begin(), names.end(), selection.EntryName);
         if (its == names.end())
         {
            change = true;
            break;
         }
      }
   }
   else
   {
      change = true;
   }

   if (change)
   {
      LiveLoadLibrary* pLiveLoadLibrary = m_pLibMgr->GetLiveLoadLibrary();

      // one of the selected entries have changed - first release all entries
      for (const auto& selection : m_LiveLoads.SelectedLiveLoads[llType])
      {
         if ( selection.pEntry != nullptr )
         {
            release_library_entry( &m_LibObserver, 
                                   selection.pEntry,
                                   pLiveLoadLibrary);
         }
      }

      m_LiveLoads.SelectedLiveLoads[llType].clear();

      // add new references
      std::vector<std::_tstring>::const_iterator its(names.begin());
      std::vector<std::_tstring>::const_iterator itsEnd(names.end());
      for ( ; its != itsEnd; its++)
      {
         const std::_tstring& strLLName = *its;

         LiveLoadSelection selection;
         selection.EntryName = strLLName;

         if ( !IsReservedLiveLoad(strLLName) )
         {
            use_library_entry( &m_LibObserver,
                               strLLName, 
                               &selection.pEntry, 
                               *pLiveLoadLibrary);
         }

         m_LiveLoads.SelectedLiveLoads[llType].insert(selection);
      }

      Fire_LiveLoadChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetTruckImpact(pgsTypes::LiveLoadType llType) const
{
   return m_LiveLoads.TruckImpact[llType];
}

void CProjectAgentImp::SetTruckImpact(pgsTypes::LiveLoadType llType,Float64 impact)
{
   m_Check.EnumIndex(llType, pgsTypes::lltLiveLoadTypeCount, _T("live load type"));
   m_Check.Number(impact, _T("dynamic load allowance"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set truck impact"));

   if ( !IsEqual(m_LiveLoads.TruckImpact[llType],impact) )
   {
      m_LiveLoads.TruckImpact[llType] = impact;
      Fire_LiveLoadChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetLaneImpact(pgsTypes::LiveLoadType llType) const
{
   return m_LiveLoads.LaneImpact[llType];
}

void CProjectAgentImp::SetLaneImpact(pgsTypes::LiveLoadType llType,Float64 impact)
{
   m_Check.EnumIndex(llType, pgsTypes::lltLiveLoadTypeCount, _T("live load type"));
   m_Check.Number(impact, _T("dynamic load allowance"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set lane impact"));

   if ( !IsEqual(m_LiveLoads.LaneImpact[llType],impact) )
   {
      m_LiveLoads.LaneImpact[llType] = impact;
      Fire_LiveLoadChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::IsReservedLiveLoad(const std::_tstring& strName) const
{
   std::vector<std::_tstring>::const_iterator iter(m_LiveLoads.ReservedLiveLoads.begin());
   std::vector<std::_tstring>::const_iterator iter_end(m_LiveLoads.ReservedLiveLoads.end());
   for ( ; iter != iter_end; iter++ )
   {
      const std::_tstring& rname = *iter;
      if ( rname == strName )
      {
         return true;
      }
   }

   return false;
}

void CProjectAgentImp::SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction action)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Set range of applicability action"));

   if ( m_Specification.RangeOfApplicabilityAction != action )
   {
      m_Specification.RangeOfApplicabilityAction = action;
      Fire_LiveLoadChanged();
   }

   edit.Commit();
}

WBFL::LRFD::RangeOfApplicabilityAction CProjectAgentImp::GetRangeOfApplicabilityAction() const
{
   return m_Specification.RangeOfApplicabilityAction;
}

std::_tstring CProjectAgentImp::GetLLDFSpecialActionText() const
{
   if (m_BridgeDescription.GetDistributionFactorMethod() == pgsTypes::DirectlyInput)
   {
      return std::_tstring(_T(" Note: The project criteria was overriden: Live load distribution factors input directly by user."));
   }
   if (m_BridgeDescription.GetDistributionFactorMethod() == pgsTypes::LeverRule)
   {
      return std::_tstring(_T("  Note: The project criteria was overriden: All live load distribution factors computed using the Lever Rule."));
   }
   else if (m_Specification.RangeOfApplicabilityAction==WBFL::LRFD::RangeOfApplicabilityAction::Ignore)
   {
      return std::_tstring(_T(" Note that range of applicability requirements are ignored. The equations in LRFD 4.6.2.2 are used regardless of their validity."));
   }
   else if (m_Specification.RangeOfApplicabilityAction==WBFL::LRFD::RangeOfApplicabilityAction::IgnoreUseLeverRule)
   {
      return std::_tstring(_T(" Note that the lever rule used to compute distribution factors if the range of applicability requirements are exceeded."));
   }
   else
   {
      return std::_tstring(); //  nothing special
   }
}

////////////////////////////////////////////////////////////////////////
// IEffectiveFlangeWidth
bool CProjectAgentImp::IgnoreEffectiveFlangeWidthLimits() const
{
   return m_Specification.bIgnoreEffectiveFlangeWidthLimits;
}

void CProjectAgentImp::IgnoreEffectiveFlangeWidthLimits(bool bIgnore)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Ignore effective flange width limits"));

   if ( bIgnore != m_Specification.bIgnoreEffectiveFlangeWidthLimits )
   {
      m_Specification.bIgnoreEffectiveFlangeWidthLimits = bIgnore;
      Fire_BridgeChanged();
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// ILossParameters
std::_tstring CProjectAgentImp::GetLossMethodDescription() const
{
   std::_tstring strLossMethod;
   PrestressLossCriteria::LossMethodType lossMethod = GetLossMethod();
   switch (lossMethod)
   {
   case PrestressLossCriteria::LossMethodType::AASHTO_REFINED:
   case PrestressLossCriteria::LossMethodType::AASHTO_REFINED_2005:
      strLossMethod = _T("Refined estimate per AASHTO LRFD ");
      strLossMethod += std::_tstring(WBFL::LRFD::LrfdCw8th(_T("5.9.5.4"), _T("5.9.3.4")));
      break;

   case PrestressLossCriteria::LossMethodType::AASHTO_LUMPSUM:
      strLossMethod = _T("Approximate lump sum estimate per AASHTO LRFD ");
      strLossMethod += std::_tstring(WBFL::LRFD::LrfdCw8th(_T("5.9.5.3"), _T("5.9.3.3")));
      break;

   case PrestressLossCriteria::LossMethodType::AASHTO_LUMPSUM_2005:
      strLossMethod = _T("Approximate estimate per AASHTO LRFD ");
      strLossMethod += std::_tstring(WBFL::LRFD::LrfdCw8th(_T("5.9.5.3"), _T("5.9.3.3")));
      break;

   case PrestressLossCriteria::LossMethodType::GENERAL_LUMPSUM:
      strLossMethod = _T("General lump sum");
      break;

   case PrestressLossCriteria::LossMethodType::WSDOT_LUMPSUM:
      strLossMethod = _T("Approximate lump sum estimate per WSDOT Bridge Design Manual");
      break;

   case PrestressLossCriteria::LossMethodType::WSDOT_LUMPSUM_2005:
      strLossMethod = _T("Approximate estimate per WSDOT Bridge Design Manual");
      break;

   case PrestressLossCriteria::LossMethodType::WSDOT_REFINED:
   case PrestressLossCriteria::LossMethodType::WSDOT_REFINED_2005:
      strLossMethod = _T("Refined estimate per WSDOT Bridge Design Manual");
      break;

   case PrestressLossCriteria::LossMethodType::TXDOT_REFINED_2004:
      strLossMethod = _T("Refined estimate per TxDOT Bridge Design Manual");
      break;

   case PrestressLossCriteria::LossMethodType::TXDOT_REFINED_2013:
      strLossMethod = _T("Refined estimate per TxDOT Research Report 0-6374-2");
      break;

   case PrestressLossCriteria::LossMethodType::TIME_STEP:
      strLossMethod = _T("Time Step");
      switch (GetTimeDependentModel())
      {
      case PrestressLossCriteria::TimeDependentConcreteModelType::AASHTO:
         strLossMethod += std::_tstring(_T(" (AASHTO LRFD)"));
         break;
      case PrestressLossCriteria::TimeDependentConcreteModelType::ACI209:
         strLossMethod += std::_tstring(_T(" (ACI 209R-92)"));
         break;
      case PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP:
         strLossMethod += std::_tstring(_T(" (CEB-FIP 1990)"));
         break;
      default:
         ATLASSERT(false); // this is there a new time dependent model?
      }
      break;

   default:
      ATLASSERT(false); // is there a new loss method?
   }

   return strLossMethod;
}

PrestressLossCriteria::LossMethodType CProjectAgentImp::GetLossMethod() const
{
   PrestressLossCriteria::LossMethodType loss_method;
   if ( m_Losses.bGeneralLumpSum )
   {
      loss_method = PrestressLossCriteria::LossMethodType::GENERAL_LUMPSUM;
   }
   else
   {
      const SpecLibraryEntry* pSpecEntry = GetSpecEntry(m_Specification.Name.c_str());
      loss_method = pSpecEntry->GetPrestressLossCriteria().LossMethod;
   }

   return loss_method;
}

PrestressLossCriteria::TimeDependentConcreteModelType CProjectAgentImp::GetTimeDependentModel() const
{
   const SpecLibraryEntry* pSpecEntry = GetSpecEntry(m_Specification.Name.c_str());
   return pSpecEntry->GetPrestressLossCriteria().TimeDependentConcreteModel;
}

void CProjectAgentImp::IgnoreCreepEffects(bool bIgnore)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Ignore creep effects"));

   if ( m_Losses.bIgnoreCreepEffects != bIgnore )
   {
      m_Losses.bIgnoreCreepEffects = bIgnore;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::IgnoreCreepEffects() const
{
   return m_Losses.bIgnoreCreepEffects;
}

void CProjectAgentImp::IgnoreShrinkageEffects(bool bIgnore)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Ignore shrinkage effects"));

   if ( m_Losses.bIgnoreShrinkageEffects != bIgnore )
   {
      m_Losses.bIgnoreShrinkageEffects = bIgnore;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::IgnoreShrinkageEffects() const
{
   return m_Losses.bIgnoreShrinkageEffects;
}

void CProjectAgentImp::IgnoreRelaxationEffects(bool bIgnore)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Ignore relaxation effects"));

   if ( m_Losses.bIgnoreRelaxationEffects != bIgnore )
   {
      m_Losses.bIgnoreRelaxationEffects = bIgnore;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::IgnoreRelaxationEffects() const
{
   return m_Losses.bIgnoreRelaxationEffects;
}

void CProjectAgentImp::IgnoreTimeDependentEffects(bool bIgnoreCreep,bool bIgnoreShrinkage,bool bIgnoreRelaxation)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Ignore time dependent effects"));

   if ( m_Losses.bIgnoreCreepEffects != bIgnoreCreep || m_Losses.bIgnoreShrinkageEffects != bIgnoreShrinkage || m_Losses.bIgnoreRelaxationEffects != bIgnoreRelaxation )
   {
      m_Losses.bIgnoreCreepEffects      = bIgnoreCreep;
      m_Losses.bIgnoreShrinkageEffects  = bIgnoreShrinkage;
      m_Losses.bIgnoreRelaxationEffects = bIgnoreRelaxation;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::SetTendonPostTensionParameters(Float64 Dset,Float64 wobble,Float64 friction)
{
   m_Check.NotNegative(Dset, _T("anchor set"));
   m_Check.NotNegative(wobble, _T("wobble coefficient"));
   m_Check.NotNegative(friction, _T("friction coefficient"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set tendon post tension parameters"));

   if ( !IsEqual(m_Losses.Dset_PT,Dset) || !IsEqual(m_Losses.WobbleFriction_PT,wobble) || !IsEqual(m_Losses.FrictionCoefficient_PT,friction) )
   {
      m_Losses.Dset_PT                = Dset;
      m_Losses.WobbleFriction_PT      = wobble;
      m_Losses.FrictionCoefficient_PT = friction;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::GetTendonPostTensionParameters(Float64* Dset,Float64* wobble,Float64* friction) const
{
   *Dset     = m_Losses.Dset_PT;
   *wobble   = m_Losses.WobbleFriction_PT;
   *friction = m_Losses.FrictionCoefficient_PT;
}

void CProjectAgentImp::SetTemporaryStrandPostTensionParameters(Float64 Dset,Float64 wobble,Float64 friction)
{
   m_Check.NotNegative(Dset, _T("anchor set"));
   m_Check.NotNegative(wobble, _T("wobble coefficient"));
   m_Check.NotNegative(friction, _T("friction coefficient"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set temporary strand post tension parameters"));

   if ( !IsEqual(m_Losses.Dset_TTS,Dset) || !IsEqual(m_Losses.WobbleFriction_TTS,wobble) || !IsEqual(m_Losses.FrictionCoefficient_TTS,friction) )
   {
      m_Losses.Dset_TTS                = Dset;
      m_Losses.WobbleFriction_TTS      = wobble;
      m_Losses.FrictionCoefficient_TTS = friction;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

void CProjectAgentImp::GetTemporaryStrandPostTensionParameters(Float64* Dset,Float64* wobble,Float64* friction) const
{
   *Dset     = m_Losses.Dset_TTS;
   *wobble   = m_Losses.WobbleFriction_TTS;
   *friction = m_Losses.FrictionCoefficient_TTS;
}

void CProjectAgentImp::UseGeneralLumpSumLosses(bool bLumpSum)
{
   WBFL::EAF::EditScope edit(m_Edits, _T("Use general lump sum losses"));

   if ( bLumpSum != m_Losses.bGeneralLumpSum )
   {
      m_Losses.bGeneralLumpSum = bLumpSum;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

bool CProjectAgentImp::UseGeneralLumpSumLosses() const
{
   return m_Losses.bGeneralLumpSum;
}

Float64 CProjectAgentImp::GetBeforeXferLosses() const
{
   return m_Losses.BeforeXferLosses;
}

void CProjectAgentImp::SetBeforeXferLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set before xfer losses"));

   if ( !IsEqual(m_Losses.BeforeXferLosses,loss) )
   {
      m_Losses.BeforeXferLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAfterXferLosses() const
{
   return m_Losses.AfterXferLosses;
}

void CProjectAgentImp::SetAfterXferLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set after xfer losses"));

   if ( !IsEqual(m_Losses.AfterXferLosses,loss) )
   {
      m_Losses.AfterXferLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetLiftingLosses() const
{
   return m_Losses.LiftingLosses;
}

void CProjectAgentImp::SetLiftingLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set lifting losses"));

   if ( !IsEqual(m_Losses.LiftingLosses,loss) )
   {
      m_Losses.LiftingLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetShippingLosses() const
{
   return m_Losses.ShippingLosses;
}

void CProjectAgentImp::SetShippingLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set shipping losses"));

   if ( !IsEqual(m_Losses.ShippingLosses,loss) )
   {
      m_Losses.ShippingLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetBeforeTempStrandRemovalLosses() const
{
   return m_Losses.BeforeTempStrandRemovalLosses;
}

void CProjectAgentImp::SetBeforeTempStrandRemovalLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set before temp strand removal losses"));

   if ( !IsEqual(m_Losses.BeforeTempStrandRemovalLosses,loss) )
   {
      m_Losses.BeforeTempStrandRemovalLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAfterTempStrandRemovalLosses() const
{
   return m_Losses.AfterTempStrandRemovalLosses;
}

void CProjectAgentImp::SetAfterTempStrandRemovalLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set after temp strand removal losses"));

   if ( !IsEqual(m_Losses.AfterTempStrandRemovalLosses,loss) )
   {
      m_Losses.AfterTempStrandRemovalLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAfterDeckPlacementLosses() const
{
   return m_Losses.AfterDeckPlacementLosses;
}

void CProjectAgentImp::SetAfterDeckPlacementLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set after deck placement losses"));

   if ( !IsEqual(m_Losses.AfterDeckPlacementLosses,loss) )
   {
      m_Losses.AfterDeckPlacementLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetAfterSIDLLosses() const
{
   return m_Losses.AfterSIDLLosses;
}

void CProjectAgentImp::SetAfterSIDLLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set after SIDL losses"));

   if ( !IsEqual(m_Losses.AfterSIDLLosses,loss) )
   {
      m_Losses.AfterSIDLLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

Float64 CProjectAgentImp::GetFinalLosses() const
{
   return m_Losses.FinalLosses;
}

void CProjectAgentImp::SetFinalLosses(Float64 loss)
{
   m_Check.Number(loss, _T("prestress loss"));
   WBFL::EAF::EditScope edit(m_Edits, _T("Set final losses"));

   if ( !IsEqual(m_Losses.FinalLosses,loss) )
   {
      m_Losses.FinalLosses = loss;
      Fire_OnLossParametersChanged();
   }

   edit.Commit();
}

////////////////////////////////////////////////////////////////////////
// IValidate
UINT CProjectAgentImp::Orientation(LPCTSTR lpszOrientation)
{
   CString strOrientation(lpszOrientation);
   strOrientation.MakeUpper(); // do comparisons in upper case

   if (strOrientation.IsEmpty())
   {
      return VALIDATE_INVALID;
   }

   if ( strOrientation == _T("NORMAL") || (strOrientation.GetLength() == 1 && strOrientation[0] == 'N') )
   {
      return VALIDATE_SUCCESS;
   }

   // The text is either a skew angle or a direction. FromString throws if the text can't be read.
   const std::_tstring orientation(strOrientation);
   try
   {
      WBFL::COGO::Angle angle;
      angle.FromString(orientation);
      const Float64 value = angle.GetValue();
      return (value < -MAX_SKEW_ANGLE || MAX_SKEW_ANGLE < value) ? VALIDATE_SKEW_ANGLE : VALIDATE_SUCCESS;
   }
   catch (const WBFL::COGO::XCoordGeom&)
   {
      // not an angle, it can still be a direction
   }

   try
   {
      WBFL::COGO::Direction direction;
      direction.FromString(orientation);
      return VALIDATE_SUCCESS;
   }
   catch (const WBFL::COGO::XCoordGeom&)
   {
      return VALIDATE_INVALID;
   }
}


////////////////////////////////////////////////////////////////////////
// Helper Methods
//
bool CProjectAgentImp::ResolveLibraryConflicts(const ConflictList& rList)
{
   // NOTE: that the name of this function is misleading. It not only deals with conflicts,
   //       it also creates the library entries.
   std::_tstring new_name;

   //
   // Girders
   //
   
   // if girder name conflicts, update the name
   const GirderLibrary&  girderLibrary = m_pLibMgr->GetGirderLibrary();
   const DuctLibrary* pDuctLibrary = m_pLibMgr->GetDuctLibrary();

   // only update at bridge level if girder is set for entire bridge
   if (m_BridgeDescription.UseSameGirderForEntireBridge() &&
       rList.IsConflict(girderLibrary, m_BridgeDescription.GetGirderName(), &new_name))
   {
      m_BridgeDescription.RenameGirder(new_name.c_str());
   }

   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GroupIndexType nGirderTypeGroups = pGroup->GetGirderTypeGroupCount();
      for ( GroupIndexType girderTypeGroupIdx = 0; girderTypeGroupIdx < nGirderTypeGroups; girderTypeGroupIdx++ )
      {
         GirderIndexType firstGdrIdx,lastGdrIdx;
         std::_tstring strGirderName;

         pGroup->GetGirderTypeGroup(girderTypeGroupIdx,&firstGdrIdx,&lastGdrIdx,&strGirderName);
         if (rList.IsConflict(girderLibrary, strGirderName, &new_name))
         {
            pGroup->RenameGirder(girderTypeGroupIdx,new_name.c_str());
         }

         GirderIndexType nGirders = pGroup->GetGirderCount();
         for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            CPTData* pPTData = pGirder->GetPostTensioning();
            IndexType nDucts = pPTData->GetDuctCount();
            for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
            {
               CDuctData* pDuct = pGirder->GetPostTensioning()->GetDuct(ductIdx);
               auto strDuctName = pDuct->Name;
               std::_tstring strNewDuctName;
               if (rList.IsConflict(*pDuctLibrary, strDuctName, &strNewDuctName))
               {
                  pDuct->Name = strNewDuctName;
               }
            }

            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               DuctIndexType nDucts = pSegment->Tendons.GetDuctCount();
               for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
               {
                  CSegmentDuctData* pDuct = pSegment->Tendons.GetDuct(ductIdx);
                  auto strDuctName = pDuct->Name;
                  std::_tstring strNewDuctName;
                  if (rList.IsConflict(*pDuctLibrary, strDuctName, &strNewDuctName))
                  {
                     pDuct->Name = strNewDuctName;
                  }
               }
            }
         }
      }
   }

   // now use all the girder library entries that are in this model (this uses duct entries also)
   UseGirderLibraryEntries();


   // left traffic barrier
   const TrafficBarrierLibrary& rbarlib = m_pLibMgr->GetTrafficBarrierLibrary();
   CRailingSystem* pRailingSystem = m_BridgeDescription.GetLeftRailingSystem();

   if (rList.IsConflict(rbarlib, pRailingSystem->strExteriorRailing, &new_name))
   {
      pRailingSystem->strExteriorRailing = new_name;
   }

   const TrafficBarrierEntry* pEntry = nullptr;

   use_library_entry( &m_LibObserver,
                      pRailingSystem->strExteriorRailing,
                      &pEntry,
                      m_pLibMgr->GetTrafficBarrierLibrary());

   pRailingSystem->SetExteriorRailing(pEntry);

   if ( pRailingSystem->bUseInteriorRailing )
   {
      if (rList.IsConflict(rbarlib, pRailingSystem->strInteriorRailing, &new_name))
      {
         pRailingSystem->strInteriorRailing = new_name;
      }

      use_library_entry( &m_LibObserver,
                         pRailingSystem->strInteriorRailing,
                         &pEntry,
                        m_pLibMgr->GetTrafficBarrierLibrary());

      pRailingSystem->SetInteriorRailing(pEntry);
   }

   // right traffic barrier
   pRailingSystem = m_BridgeDescription.GetRightRailingSystem();
   if (rList.IsConflict(rbarlib, pRailingSystem->strExteriorRailing, &new_name))
   {
      pRailingSystem->strExteriorRailing = new_name;
   }

   use_library_entry( &m_LibObserver,
                      pRailingSystem->strExteriorRailing,
                      &pEntry,
                      m_pLibMgr->GetTrafficBarrierLibrary());

   pRailingSystem->SetExteriorRailing(pEntry);

   if ( pRailingSystem->bUseInteriorRailing )
   {
      if (rList.IsConflict(rbarlib, pRailingSystem->strInteriorRailing, &new_name))
      {
         pRailingSystem->strInteriorRailing = new_name;
      }

      use_library_entry( &m_LibObserver,
                         pRailingSystem->strInteriorRailing,
                         &pEntry,
                         m_pLibMgr->GetTrafficBarrierLibrary());

      pRailingSystem->SetInteriorRailing(pEntry);
   }

   // Spec Library
   const SpecLibrary& rspeclib = *(m_pLibMgr->GetSpecLibrary());
   if (rList.IsConflict(rspeclib, m_Specification.Name, &new_name))
   {
      m_Specification.Name = new_name;
   }


   // a little game here to set up the spec library entry
   // when the library manager is set, PGSuper latches onto the first
   // spec lib entry. We need to release that entry and hook onto the
   // the real entry. Save the current name, clear the m_Specification.Name data entry
   // so it looks like the spec is being changed, then set the specification
   std::_tstring specName = m_Specification.Name;
   m_Specification.Name = _T("");
   InitSpecification(specName);

   // now that the spec library entry has been set, see if there are any obsolete
   // values in the library that need to be brought into the project agent
   const auto& refactored_spec_library_parameters = m_Specification.pEntry->GetRefactoredParameters();
   if (refactored_spec_library_parameters.HasLoadFactors() )
   {
      // recover parameters that are no longer part of the spec library entry
      for ( int i = 0; i < 6; i++ )
      {
         pgsTypes::LimitState ls = (pgsTypes::LimitState)i;
         Float64 min, max;
         std::tie(min,max) = refactored_spec_library_parameters.GetDCLoadFactors(ls);
         m_LoadFactors.SetDC(ls,min, max);

         std::tie(min,max) = refactored_spec_library_parameters.GetDWLoadFactors(ls);
         m_LoadFactors.SetDW(ls, min, max);

         std::tie(min,max) = refactored_spec_library_parameters.GetLLIMLoadFactors(ls);
         m_LoadFactors.SetLLIM(ls, min, max);
      }
   }

   if (refactored_spec_library_parameters.HasLumpSumLosses()) // old general lump sum method
   {
      m_Losses.bGeneralLumpSum               = true;
      m_Losses.BeforeXferLosses              = refactored_spec_library_parameters.GetBeforeXferLosses();
      m_Losses.AfterXferLosses               = refactored_spec_library_parameters.GetAfterXferLosses();
      m_Losses.LiftingLosses                 = refactored_spec_library_parameters.GetLiftingLosses();
      m_Losses.ShippingLosses                = refactored_spec_library_parameters.GetShippingLosses();
      m_Losses.BeforeTempStrandRemovalLosses = refactored_spec_library_parameters.GetBeforeTempStrandRemovalLosses();
      m_Losses.AfterTempStrandRemovalLosses  = refactored_spec_library_parameters.GetAfterTempStrandRemovalLosses();
      m_Losses.AfterDeckPlacementLosses      = refactored_spec_library_parameters.GetAfterDeckPlacementLosses();
      m_Losses.AfterSIDLLosses               = refactored_spec_library_parameters.GetAfterSIDLLosses();
      m_Losses.FinalLosses                   = refactored_spec_library_parameters.GetFinalLosses();
   }

   if (refactored_spec_library_parameters.HasPTParameters() )
   {
      m_Losses.Dset_PT                = refactored_spec_library_parameters.GetAnchorSet();
      m_Losses.WobbleFriction_PT      = refactored_spec_library_parameters.GetWobbleFrictionCoefficient();
      m_Losses.FrictionCoefficient_PT = refactored_spec_library_parameters.GetFrictionCoefficient();

      m_Losses.Dset_TTS                = m_Losses.Dset_PT;
      m_Losses.WobbleFriction_TTS      = m_Losses.WobbleFriction_PT;
      m_Losses.FrictionCoefficient_TTS = m_Losses.FrictionCoefficient_PT;
   }


   // Rating Library
   const RatingLibrary& rratinglib = *(m_pLibMgr->GetRatingLibrary());
   if (rList.IsConflict(rratinglib, m_Rating.Name, &new_name))
   {
      m_Rating.Name = new_name;
   }


   // a little game here to set up the spec library entry
   // when the library manager is set, PGSuper latches onto the first
   // spec lib entry. We need to release that entry and hook onto the
   // the real entry. Save the current name, clear the m_Specification.Name data entry
   // so it looks like the spec is being changed, then set the specification
   std::_tstring ratingSpecName = m_Rating.Name;
   m_Rating.Name = _T("");
   InitRatingSpecification(ratingSpecName);

   if (rList.AreThereAnyConflicts())
   {
      Fire_OnLibraryConflictResolved();
   }
  
   SpecificationChanged(true);
   RatingSpecificationChanged(true);

   return true;
}

void CProjectAgentImp::UpdateJackingForce()
{
   if ( !m_bUpdateJackingForce )
   {
      return; // jacking force is up to date
   }

   // this parameter is to prevent a problem with recursion
   // it must be a static data member
   static bool bUpdating = true;
   if ( bUpdating )
   {
      return;
   }

   bUpdating = true;

   // If the jacking force in the strands is computed by PGSuper, update the
   // jacking force to reflect the maximum value for the current specifications
   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
            for ( Uint16 i = 0; i < 4; i++ )
            {
               pgsTypes::StrandType strandType = (pgsTypes::StrandType)(i);
               if ( pSegment->Strands.IsPjackCalculated(strandType) )
               {
                  pSegment->Strands.SetPjack(strandType,GetMaxPjack(segmentKey,strandType, pSegment->Strands.GetStrandCount(strandType)));
               }
            }
         } // segment loop
      } // girder loop
   } // group loop

   m_bUpdateJackingForce = false;
   bUpdating = false;
}

void CProjectAgentImp::UpdateJackingForce(const CSegmentKey& segmentKey)
{
   CPrecastSegmentData* pSegment = GetSegment(segmentKey);

   for ( Uint16 i = 0; i < 4; i++ )
   {
      pgsTypes::StrandType strandType = (pgsTypes::StrandType)i;
      if ( pSegment->Strands.IsPjackCalculated(strandType) )
      {
         pSegment->Strands.SetPjack(strandType,GetMaxPjack(segmentKey,strandType,pSegment->Strands.GetStrandCount(strandType)));
      }
   }
}

void CProjectAgentImp::DealWithGirderLibraryChanges(bool fromLibrary)
{
// more work required here - check number of strands, pjack, all stuff changed in CGirderData::ResetPrestressData()
//  PROGRAM WILL CRASH IF:
   // number of strands is incompatible with library strand grid
   // debonding data when number of strands in grid changes - so just blast debond data
   // ATLASSERT IF
   // debond length exceeds 1/2 girder length
#pragma Reminder("Need thorough check of library changes affect to project data")

   GET_IFACE(IPretensionForce,pPrestress);

   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);

      GirderIndexType nGirders = pGroup->GetGirderCount();
      for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

         const GirderLibraryEntry* pGdrEntry = pGirder->GetGirderLibraryEntry();

         auto beamFactory = pGdrEntry->GetBeamFactory();
         auto splicedBeamFactory = std::dynamic_pointer_cast<PGS::Beams::SplicedBeamFactory>(beamFactory);

         std::vector<pgsTypes::SegmentVariationType> variations;
         if (splicedBeamFactory)
         {
            variations = splicedBeamFactory->GetSupportedSegmentVariations(pGdrEntry->IsVariableDepthSectionEnabled());
         }

         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);

            CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);

            // Convert legacy debond data if needed
            ConvertLegacyDebondData(pSegment, pGdrEntry);
            ConvertLegacyExtendedStrandData(pSegment, pGdrEntry);

            // rdp - 11/1/2014 - Mantis 421
            // Added capability to change adjustable strand type from straight to harped in project data. Previously,
            // this was set in library entry only. This is the earliest possible location to intercept discrepancy 
            // between library entry and project data and to set project data correctly for a given library
            // setting.
            pgsTypes::AdjustableStrandType asType    = pSegment->Strands.GetAdjustableStrandType();
            pgsTypes::AdjustableStrandType asLibType = pGdrEntry->GetAdjustableStrandType();
            
            if(asLibType==pgsTypes::asStraight && asType==pgsTypes::asHarped)
            {
               // Library and project are out of sync - this is probably due to 421 version update, but may
               // also be due to a library change. Change project data to match library
               pSegment->Strands.SetAdjustableStrandType(pgsTypes::asStraight);
            }
            else if(asLibType==pgsTypes::asHarped && asType==pgsTypes::asStraight)
            {
               pSegment->Strands.SetAdjustableStrandType(pgsTypes::asHarped);
            }

            ValidateStrands(segmentKey,pSegment,fromLibrary);
   
            // make sure debond data is consistent with design algorithm
            Float64 xfer_length = pPrestress->GetTransferLength(segmentKey,pgsTypes::Straight, pgsTypes::TransferLengthType::Minimum); // this is related to debonding so we assume only straight strands are debonded
            Float64 ndb, minDist;
            bool bMinDist;
            pGdrEntry->GetMinDistanceBetweenDebondSections(&ndb, &bMinDist, &minDist);

            GET_IFACE(IMaterials, pMaterials);
            Float64 ndb_max = pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC ? 24.0 : 60.0;

            bool bTooSmall = ndb < ndb_max ? true : false;
            if (bMinDist)
            {
               bTooSmall &= ::IsLT(minDist, xfer_length, 0.001) ? true : false;
            }

            if (bTooSmall)
            {
               std::_tostringstream os;
               SegmentIndexType nSegments = pGirder->GetSegmentCount();
               if ( 1 < nSegments )
               {
                  os << _T("Group ") << LABEL_GROUP(segmentKey.groupIndex) << _T(" Girder ") << LABEL_GIRDER(segmentKey.girderIndex) << _T(" Segment ") << LABEL_SEGMENT(segmentKey.segmentIndex);
               }
               else
               {
                  os << _T("Span ") << LABEL_SPAN(segmentKey.groupIndex) << _T(" Girder ") << LABEL_GIRDER(segmentKey.girderIndex);
               }
               os << _T(": The minimum longitudinal spacing of debonding termination locations in the girder library is shorter than the transfer length (e.g., ") << ndb_max << Sub2(_T("d"),_T("b")) << _T(". This may cause the debonding design algorithm to generate designs that do not pass a specification check.") << std::endl;
               AddSegmentStatusItem(segmentKey, _T("PGS.Girder.DebondSpacing"), os.str() );
            }


            ////
            if (splicedBeamFactory)
            {
               auto found = std::find(std::begin(variations), std::end(variations), pSegment->GetVariationType());
               if (found == std::end(variations))
               {
                  // the current setting for segment variation is no longer a valid
                  // value, so change it to the first available value
                  pSegment->SetVariationType(variations.front());
               }
            }
         } // segment loop
      } // girder loop
   } // grooup loop
}

void CProjectAgentImp::AddSegmentStatusItem(const CSegmentKey& segmentKey, LPCTSTR rule, const std::_tstring& message)
{
   // first post message
   GET_IFACE(IEAFStatusCenter,pStatusCenter);
   StatusItemIDType st_id = pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, rule, message.c_str(), PGS::MakeGirderLocation(segmentKey, GIRDERDLG_PAGE_GENERAL)));

   // then store message id's for a segment
   StatusIterator iter = m_CurrentGirderStatusItems.find(segmentKey);
   if (iter == m_CurrentGirderStatusItems.end())
   {
      // not found, must insert
      std::pair<StatusContainer::iterator, bool> itbp = m_CurrentGirderStatusItems.insert(StatusContainer::value_type(segmentKey, std::vector<StatusItemIDType>() ));
      ATLASSERT(itbp.second);
      itbp.first->second.push_back(st_id);
   }
   else
   {
      iter->second.push_back(st_id);
   }
}

void CProjectAgentImp::RemoveSegmentStatusItems(const CSegmentKey& segmentKey)
{
   GET_IFACE_NOCHECK(IEAFStatusCenter,pStatusCenter);

   StatusIterator iter( m_CurrentGirderStatusItems.find(segmentKey) );
   if (iter != m_CurrentGirderStatusItems.end())
   {
      std::vector<StatusItemIDType>& rvec = iter->second;

      // remove all status items
      std::vector<StatusItemIDType>::iterator viter(rvec.begin());
      std::vector<StatusItemIDType>::iterator viterEnd(rvec.end());
      for ( ; viter != viterEnd; viter++)
      {
         StatusItemIDType id = *viter;
         pStatusCenter->RemoveByID(id);
      }

      rvec.clear();
   }
}

void CProjectAgentImp::InitSpecification(const std::_tstring& spec)
{
   if ( m_Specification.Name != spec )
   {
      m_Specification.Name.erase();
      m_Specification.Name = spec;

      release_library_entry( &m_LibObserver, 
                             m_Specification.pEntry,
                             *(m_pLibMgr->GetSpecLibrary()) );

      use_library_entry( &m_LibObserver,
                         m_Specification.Name,
                         &m_Specification.pEntry,
                         *(m_pLibMgr->GetSpecLibrary()) );

      WBFL::LRFD::BDSManager::SetEdition( m_Specification.pEntry->GetSpecificationCriteria().GetEdition() );
      WBFL::LRFD::BDSManager::SetUnits( m_Specification.pEntry->GetSpecificationCriteria().Units );
   }
}

void CProjectAgentImp::InitRatingSpecification(const std::_tstring& spec)
{
   if ( m_Rating.Name != spec )
   {
      m_Rating.Name.erase();
      m_Rating.Name = spec;

      release_library_entry( &m_LibObserver, 
                             m_Rating.pEntry,
                             *(m_pLibMgr->GetRatingLibrary()) );

      use_library_entry( &m_LibObserver,
                         m_Rating.Name,
                         &m_Rating.pEntry,
                         *(m_pLibMgr->GetRatingLibrary()) );

      WBFL::Tools::RequireFound(m_Rating.pEntry, m_Rating.Name.c_str()); // a file can have a name that isn't in its library. Edits check the name first.
      WBFL::LRFD::MBEManager::SetEdition( m_Rating.pEntry->GetSpecificationVersion() );

      // update live load factors
      if ( m_Rating.pEntry->GetSpecificationVersion() < WBFL::LRFD::MBEManager::Edition::SecondEditionWith2013Interims )
      {
         const CLiveLoadFactorModel& design_inventory_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::lrDesign_Inventory);
         if ( !design_inventory_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_Inventory]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_Inventory] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel& design_operating_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::lrDesign_Operating);
         if ( !design_operating_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_Operating]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_Operating] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel& legal_routine_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::lrLegal_Routine);
         if ( !legal_routine_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_LegalRoutine]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_LegalRoutine] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel& legal_special_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::lrLegal_Special);
         if ( !legal_special_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_LegalSpecial]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_LegalSpecial] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel& permit_routine_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::lrPermit_Routine);
         if ( !permit_routine_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine]    = COMPUTE_LLDF;
         }

         if ( m_Rating.SpecialPermitType == pgsTypes::ptSingleTripWithEscort )
         {
            const CLiveLoadFactorModel& permit_special_single_trip_escorted_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::ptSingleTripWithEscort);
            if ( !permit_special_single_trip_escorted_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else if ( m_Rating.SpecialPermitType == pgsTypes::ptSingleTripWithTraffic )
         {
            const CLiveLoadFactorModel& permit_special_single_trip_traffic_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::ptSingleTripWithTraffic);
            if ( !permit_special_single_trip_traffic_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else if ( m_Rating.SpecialPermitType == pgsTypes::ptMultipleTripWithTraffic )
         {
            const CLiveLoadFactorModel& permit_special_multiple_trip_traffic_model = m_Rating.pEntry->GetLiveLoadFactorModel(pgsTypes::ptMultipleTripWithTraffic);
            if ( !permit_special_multiple_trip_traffic_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else
         {
            ATLASSERT(false); // should never get here
         }
      }
      else
      {
         const CLiveLoadFactorModel2& design_inventory_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrDesign_Inventory);
         if ( !design_inventory_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_Inventory]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_Inventory] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel2& design_operating_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrDesign_Operating);
         if ( !design_operating_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_Operating]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_Operating] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel2& legal_routine_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrLegal_Routine);
         if ( !legal_routine_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_LegalRoutine]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_LegalRoutine] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel2& legal_special_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrLegal_Special);
         if ( !legal_special_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthI_LegalSpecial]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_LegalSpecial] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel2& emergency_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrLegal_Emergency);
         if (!emergency_model.AllowUserOverride())
         {
            m_Rating.gLL[pgsTypes::StrengthI_LegalEmergency] = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceIII_LegalEmergency] = COMPUTE_LLDF;
         }

         const CLiveLoadFactorModel2& permit_routine_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::lrPermit_Routine);
         if ( !permit_routine_model.AllowUserOverride() )
         {
            m_Rating.gLL[pgsTypes::StrengthII_PermitRoutine]  = COMPUTE_LLDF;
            m_Rating.gLL[pgsTypes::ServiceI_PermitRoutine]    = COMPUTE_LLDF;
         }

         if ( m_Rating.SpecialPermitType == pgsTypes::ptSingleTripWithEscort )
         {
            const CLiveLoadFactorModel2& permit_special_single_trip_escorted_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::ptSingleTripWithEscort);
            if ( !permit_special_single_trip_escorted_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else if ( m_Rating.SpecialPermitType == pgsTypes::ptSingleTripWithTraffic )
         {
            const CLiveLoadFactorModel2& permit_special_single_trip_traffic_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::ptSingleTripWithTraffic);
            if ( !permit_special_single_trip_traffic_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else if ( m_Rating.SpecialPermitType == pgsTypes::ptMultipleTripWithTraffic )
         {
            const CLiveLoadFactorModel2& permit_special_multiple_trip_traffic_model = m_Rating.pEntry->GetLiveLoadFactorModel2(pgsTypes::ptMultipleTripWithTraffic);
            if ( !permit_special_multiple_trip_traffic_model.AllowUserOverride() )
            {
               m_Rating.gLL[pgsTypes::StrengthII_PermitSpecial]  = COMPUTE_LLDF;
               m_Rating.gLL[pgsTypes::ServiceI_PermitSpecial]    = COMPUTE_LLDF;
            }
         }
         else
         {
            ATLASSERT(false); // should never get here
         }
      }
   }
}

Float64 CProjectAgentImp::GetMaxPjack(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType nStrands) const
{
   if ( type == pgsTypes::Permanent )
   {
      type = pgsTypes::Straight;
   }

   GET_IFACE(IPretensionForce,pPrestress);
   return pPrestress->GetPjackMax(segmentKey,*GetStrandMaterial(segmentKey,type),nStrands);
}

Float64 CProjectAgentImp::GetMaxPjack(const CSegmentKey& segmentKey,StrandIndexType nStrands,const WBFL::Materials::PsStrand* pStrand) const
{
   GET_IFACE(IPretensionForce,pPrestress);
   return pPrestress->GetPjackMax(segmentKey,*pStrand,nStrands);
}


HRESULT CProjectAgentImp::FireContinuityRelatedSpanChange(const CSpanKey& spanKey,Uint32 lHint)
{
   // Some individual girder changes can affect an entire girderline
   SpanIndexType startSpanIdx = (spanKey.spanIndex == ALL_SPANS ? 0 : spanKey.spanIndex);
   SpanIndexType endSpanIdx   = (spanKey.spanIndex == ALL_SPANS ? m_BridgeDescription.GetSpanCount()-1 : startSpanIdx);
   for ( SpanIndexType spanIdx = startSpanIdx; spanIdx <= endSpanIdx; spanIdx++ )
   {
      const CSpanData2* pSpan = m_BridgeDescription.GetSpan(spanIdx);
      if (nullptr==pSpan)
      {
         // Events should not be coming for non-existent spans, but let's avoid crashing...
         ATLASSERT(0);
         Fire_BridgeChanged();
         continue;
      }

      const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(pSpan);
      if (nullptr==pGroup)
      {
         ATLASSERT(0);
         Fire_BridgeChanged();
         continue;
      }

      GroupIndexType grpIdx = pGroup->GetIndex();

      GirderIndexType continuityGirderIdx = (spanKey.girderIndex == ALL_GIRDERS) ? 0 : spanKey.girderIndex;
      CGirderKey girderKey(grpIdx,continuityGirderIdx);
      
      GET_IFACE(IContinuity,pContinuity);
      if (pContinuity->IsContinuityFullyEffective(girderKey))
      {
         grpIdx = ALL_GROUPS; // assume the entire girder line is affected...specify change affects all groups
      }

      CGirderKey key(grpIdx,spanKey.girderIndex);
      Fire_GirderChanged(key, lHint);

      // we only want to do this once per girder, which a girder can cover more than one span.
      // get the last span in the current group
      const CSpanData2* pLastSpan = pGroup->GetPier(pgsTypes::metEnd)->GetPrevSpan();

      // move the span index to the last span in this group
      // so that when we increment spanIdx it goes into the next group
      spanIdx = pLastSpan->GetIndex();
   }
   return S_OK;
}

CPrecastSegmentData* CProjectAgentImp::GetSegment(const CSegmentKey& segmentKey)
{
   CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   return pGirder->GetSegment(segmentKey.segmentIndex);
}

const CPrecastSegmentData* CProjectAgentImp::GetSegment(const CSegmentKey& segmentKey) const
{
   const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   return pGirder->GetSegment(segmentKey.segmentIndex);
}

void CProjectAgentImp::CreatePrecastGirderBridgeTimelineEvents()
{
   const SpecLibraryEntry* pSpecEntry = GetSpecEntry(m_Specification.Name.c_str());

   // need to capture the mapping between user defined load IDs and event indicies
   // when we clear the timeline, the mapping is lost
   CTimelineManager* pTimelineManager = m_BridgeDescription.GetTimelineManager();
   std::map<IDType,IndexType> loadMap;
   bool bOldLoads = false; // lets us know if we have old loads
   IndexType oldBridgeSite1EventIndex(INVALID_INDEX), oldBridgeSite2EventIndex(INVALID_INDEX), oldBridgeSite3EventIndex(INVALID_INDEX); // we will capture the event index for the old bridge site loads here... we'll need them for old lad mapper
   if ( m_bUpdateUserDefinedLoads )
   {
      // this is an old file so get the loading from the load manager
      bOldLoads = true;
      IndexType nLoads = m_LoadManager.GetPointLoadCount();
      for ( IndexType loadIdx = 0; loadIdx < nLoads; loadIdx++ )
      {
         const CPointLoadData* pLoad = m_LoadManager.GetPointLoad(loadIdx);
         ATLASSERT(pLoad->m_StageIndex != INVALID_INDEX);
         loadMap.insert(std::make_pair(pLoad->m_ID,pLoad->m_StageIndex));
      }

      nLoads = m_LoadManager.GetDistributedLoadCount();
      for ( IndexType loadIdx = 0; loadIdx < nLoads; loadIdx++ )
      {
         const CDistributedLoadData* pLoad = m_LoadManager.GetDistributedLoad(loadIdx);
         ATLASSERT(pLoad->m_StageIndex != INVALID_INDEX);
         loadMap.insert(std::make_pair(pLoad->m_ID,pLoad->m_StageIndex));
      }

      nLoads = m_LoadManager.GetMomentLoadCount();
      for ( IndexType loadIdx = 0; loadIdx < nLoads; loadIdx++ )
      {
         const CMomentLoadData* pLoad = m_LoadManager.GetMomentLoad(loadIdx);
         ATLASSERT(pLoad->m_StageIndex != INVALID_INDEX);
         loadMap.insert(std::make_pair(pLoad->m_ID,pLoad->m_StageIndex));
      }

      m_bUpdateUserDefinedLoads = false;
   }
   else
   {
      EventIndexType nEvents = pTimelineManager->GetEventCount();
      for ( EventIndexType eventIdx = 0; eventIdx < nEvents; eventIdx++ )
      {
         CTimelineEvent* pEvent = pTimelineManager->GetEventByIndex(eventIdx);
         CApplyLoadActivity& loadActivity = pEvent->GetApplyLoadActivity();
         if ( loadActivity.IsEnabled() && loadActivity.IsUserLoadApplied() )
         {
            IndexType nUserLoads = loadActivity.GetUserLoadCount();
            for ( IndexType userLoadIdx = 0; userLoadIdx < nUserLoads; userLoadIdx++ )
            {
               LoadIDType loadID = loadActivity.GetUserLoadID(userLoadIdx);

               if (pEvent->GetCastDeckActivity().IsEnabled() || pEvent->GetApplyLoadActivity().IsIntermediateDiaphragmLoadApplied() )
               {
                  loadMap.insert(std::make_pair(loadID, 2));
               }
               else if (pEvent->GetApplyLoadActivity().IsRailingSystemLoadApplied())
               {
                  loadMap.insert(std::make_pair(loadID, 3));
               }
               else if (pEvent->GetApplyLoadActivity().IsLiveLoadApplied())
               {
                  loadMap.insert(std::make_pair(loadID, 4));
               }
               else
               {
                  ATLASSERT(false);
               }
            }
         }
      }
   }

   pTimelineManager->Clear();

   // get a list of all the segment IDs. it is needed in a couple locations below
   std::set<SegmentIDType> segmentIDs;
   GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      const CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            const CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
            SegmentIDType segmentID = pSegment->GetID();
            std::pair<std::set<SegmentIDType>::iterator,bool> result = segmentIDs.insert(segmentID);
            ATLASSERT(result.second == true);
         }
      }
   }

   // NOTE: The actual timing doesn't matter since we aren't doing a true time-step analysis
   // We will just use reasonable times so the sequence is correct

   // Casting yard stage... starts at day 0 when strands are stressed
   // The activities in this stage includes prestress release, lifting and storage
   const auto& creep_criteria = pSpecEntry->GetCreepCriteria();
   std::unique_ptr<CTimelineEvent> pTimelineEvent = std::make_unique<CTimelineEvent>();
   pTimelineEvent->SetDay(0);
   pTimelineEvent->SetDescription(_T("Construct Girders, Erect Piers"));
   pTimelineEvent->GetConstructSegmentsActivity().Enable();
   pTimelineEvent->GetConstructSegmentsActivity().SetTotalCuringDuration(  WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime,WBFL::Units::Measure::Day));
   pTimelineEvent->GetConstructSegmentsActivity().SetRelaxationTime(WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime,WBFL::Units::Measure::Day));
   pTimelineEvent->GetConstructSegmentsActivity().AddSegments(segmentIDs);

   // assume piers are erected at the same time girders are being constructed
   pTimelineEvent->GetErectPiersActivity().Enable();
   PierIndexType nPiers = m_BridgeDescription.GetPierCount();
   for ( PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++ )
   {
      const CPierData2* pPier = m_BridgeDescription.GetPier(pierIdx);
      PierIDType pierID = pPier->GetID();
      pTimelineEvent->GetErectPiersActivity().AddPier(pierID);
   }

   EventIndexType eventIdx;
   pTimelineManager->AddTimelineEvent(pTimelineEvent.release(), true, &eventIdx);

   // Erect girders. It is assumed that girders are transported, erected, and temporary strands 
   // are removed all on the same day. Assuming max construction sequence (D120). The actual
   // don't matter unless the user switches to time-step analysis.
   pTimelineEvent = std::make_unique<CTimelineEvent>();
   Float64 day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration1Max,WBFL::Units::Measure::Day);
   Float64 maxDay = 28.0;
   day = Max(day,maxDay);
   maxDay += 1.0;
   pTimelineEvent->SetDay( day );
   pTimelineEvent->SetDescription(_T("Erect Girders"));
   pTimelineEvent->GetErectSegmentsActivity().Enable();
   pTimelineEvent->GetErectSegmentsActivity().AddSegments(segmentIDs);
   pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
   maxDay = pTimelineEvent->GetDay();
   pTimelineEvent.release();

   pgsTypes::SupportedDeckType deckType = m_BridgeDescription.GetDeckDescription()->GetDeckType();

   Float64 deck_diaphragm_curing_duration = 0; // we assume composite deck locks in creep deflections. Girder creep occurs over the curing duration. Set the duration to 0 day to avoid creep deflection
   if (IsNonstructuralDeck(deckType))
   {
      // deck is non-composite or there is no deck so creep can continue
      deck_diaphragm_curing_duration = Min(WBFL::Units::ConvertFromSysUnits(creep_criteria.TotalCreepDuration - creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day), 28.0);
   }

   if ( IsJointSpacing(m_BridgeDescription.GetGirderSpacingType()) && m_BridgeDescription.HasStructuralLongitudinalJoints() )
   {
      // No deck
      // 1) Diaphragms
      // 2) Joints

      // deck or overlay
      // 1) Diaphragms
      // 2) Joints
      // 3) Deck
      pTimelineEvent = std::make_unique<CTimelineEvent>();
      day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day);
      day = Max(day, maxDay);
      pTimelineEvent->SetDay(day);
      pTimelineEvent->SetDescription(_T("Cast Diaphragms"));
      pTimelineEvent->GetApplyLoadActivity().ApplyIntermediateDiaphragmLoad();
      pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
      maxDay = pTimelineEvent->GetDay() + 1;
      pTimelineEvent.release();

      pTimelineEvent = std::make_unique<CTimelineEvent>();
      day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day) + 1.0;
      day = Max(day, maxDay);
      pTimelineEvent->SetDay(day);
      pTimelineEvent->SetDescription(_T("Cast Longitudinal Joints"));

      pTimelineEvent->GetCastLongitudinalJointActivity().Enable();
      pTimelineEvent->GetCastLongitudinalJointActivity().SetTotalCuringDuration(1.0); // day
      pTimelineEvent->GetCastLongitudinalJointActivity().SetActiveCuringDuration(1.0); // day
      pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
      maxDay = pTimelineEvent->GetDay() + 1;
      pTimelineEvent.release();
      oldBridgeSite1EventIndex = eventIdx;

      if ( deckType != pgsTypes::sdtNone)
      {
         pTimelineEvent = std::make_unique<CTimelineEvent>();
         day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day) + 2.0;
         day = Max(day, maxDay);
         pTimelineEvent->SetDay(day);


         pTimelineEvent->SetDescription(GetCastDeckEventName(deckType));
         pTimelineEvent->GetCastDeckActivity().Enable();
         pTimelineEvent->GetCastDeckActivity().SetCastingType(CCastDeckActivity::Continuous); // this is the only option supported for PGSuper models
         pTimelineEvent->GetCastDeckActivity().SetTotalCuringDuration(deck_diaphragm_curing_duration); // day
         pTimelineEvent->GetCastDeckActivity().SetActiveCuringDuration(deck_diaphragm_curing_duration); // day
         pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
         maxDay = pTimelineEvent->GetDay() + 1;
         pTimelineEvent.release();
         oldBridgeSite1EventIndex = eventIdx;
      }
   }
   else
   {
      // Cast deck & diaphragms
      pTimelineEvent = std::make_unique<CTimelineEvent>();
      day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day);
      day = Max(day, maxDay);
      pTimelineEvent->SetDay(day);
      pTimelineEvent->SetDescription(_T("Cast Diaphragms"));

      pTimelineEvent->GetApplyLoadActivity().ApplyIntermediateDiaphragmLoad();
      pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
      maxDay = pTimelineEvent->GetDay() + 1;
      pTimelineEvent.release();
      oldBridgeSite1EventIndex = eventIdx;

      if (deckType != pgsTypes::sdtNone)
      {
         pTimelineEvent = std::make_unique<CTimelineEvent>();
         day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day);
         day = Max(day, maxDay);
         pTimelineEvent->SetDay(day);
         pTimelineEvent->SetDescription(GetCastDeckEventName(deckType));
         pTimelineEvent->GetCastDeckActivity().Enable();
         pTimelineEvent->GetCastDeckActivity().SetCastingType(CCastDeckActivity::Continuous); // this is the only option supported for PGSuper models
         pTimelineEvent->GetCastDeckActivity().SetTotalCuringDuration(deck_diaphragm_curing_duration); // day
         pTimelineEvent->GetCastDeckActivity().SetActiveCuringDuration(deck_diaphragm_curing_duration); // day
         pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
         maxDay = pTimelineEvent->GetDay() + 1;
         pTimelineEvent.release();
         oldBridgeSite1EventIndex = eventIdx;
      }
   }

   // traffic barrier/superimposed dead loads
   pTimelineEvent = std::make_unique<CTimelineEvent>();
   day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max,WBFL::Units::Measure::Day) + deck_diaphragm_curing_duration;
   day = Max(day,maxDay);
   pTimelineEvent->SetDay( day ); // deck is continuous
   pTimelineEvent->GetApplyLoadActivity().ApplyRailingSystemLoad();

   pgsTypes::WearingSurfaceType wearingSurface = m_BridgeDescription.GetDeckDescription()->WearingSurface;
   if (  wearingSurface == pgsTypes::wstSacrificialDepth || wearingSurface == pgsTypes::wstOverlay )
   {
      pTimelineEvent->SetDescription(_T("Final without Live Load"));
      if ( wearingSurface == pgsTypes::wstOverlay )
      {
         pTimelineEvent->GetApplyLoadActivity().ApplyOverlayLoad();
      }
   }
   else
   {
      pTimelineEvent->SetDescription(_T("Install Railing System"));
   }
   pTimelineManager->AddTimelineEvent(pTimelineEvent.get(),true,&eventIdx);
   maxDay = pTimelineEvent->GetDay() + 1;
   pTimelineEvent.release();
   oldBridgeSite2EventIndex = eventIdx; // "bridge site 2 loads are always applied with the railing system

   if ( wearingSurface == pgsTypes::wstFutureOverlay )
   {
      pTimelineEvent = std::make_unique<CTimelineEvent>();
      day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day) + deck_diaphragm_curing_duration + 1.0;
      day = Max(day, maxDay);
      pTimelineEvent->SetDay( day ); 
      pTimelineEvent->SetDescription(_T("Final without Live Load"));
      pTimelineEvent->GetApplyLoadActivity().ApplyOverlayLoad();
      pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
      maxDay = pTimelineEvent->GetDay() + 1;
      pTimelineEvent.release();
   }

   // live load
   pTimelineEvent = std::make_unique<CTimelineEvent>();
   day = WBFL::Units::ConvertFromSysUnits(creep_criteria.XferTime + creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day) + deck_diaphragm_curing_duration + 1.0;
   day = Max(day, maxDay);
   pTimelineEvent->SetDay( day );
   pTimelineEvent->SetDescription(_T("Final with Live Load"));
   pTimelineEvent->GetApplyLoadActivity().ApplyLiveLoad();
   pTimelineEvent->GetApplyLoadActivity().ApplyRatingLiveLoad();
   pTimelineEvent->GetGeometryControlActivity().SetGeometryControlEventType(pgsTypes::gcaGeometryControlEvent); // precast bridges have this hard-coded
   pTimelineManager->AddTimelineEvent(pTimelineEvent.get(), true, &eventIdx);
   maxDay = pTimelineEvent->GetDay() + 1;
   pTimelineEvent.release();
   oldBridgeSite3EventIndex = eventIdx;

   // user defined loads
   std::map<IDType,IndexType>::iterator loadIter(loadMap.begin());
   std::map<IDType,IndexType>::iterator loadIterEnd(loadMap.end());
   for ( ; loadIter != loadIterEnd; loadIter++ )
   {
      IDType loadID = loadIter->first;
      EventIndexType eventIdx = loadIter->second;
      switch (eventIdx)
      {
      case 2:
         eventIdx = oldBridgeSite1EventIndex;
         break;
      case 3:
         eventIdx = oldBridgeSite2EventIndex;
         break;
      case 4:
         eventIdx = oldBridgeSite3EventIndex;
         break;

      default:
         ATLASSERT(false); // should never get here
      }
      CTimelineEvent* pEvent = pTimelineManager->GetEventByIndex(eventIdx);
      pEvent->GetApplyLoadActivity().AddUserLoad(loadID);
   }
}

// Static functions for checking direct strand fills
bool IsValidStraightStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry)
{
    StrandIndexType ns =  pGirderEntry->GetNumStraightStrandCoordinates();

    CDirectStrandFillCollection::const_iterator it    = pFill->begin();
    CDirectStrandFillCollection::const_iterator itend = pFill->end();

    while(it != itend)
    {
       const CDirectStrandFillInfo& rInfo = *it;
       if (rInfo.permStrandGridIdx < ns)
       {
          Float64 xs, xe, ys, ye;
          bool candb;
          pGirderEntry->GetStraightStrandCoordinates(rInfo.permStrandGridIdx, &xs, &ys, &xe, &ye, &candb);
          ATLASSERT(rInfo.numFilled ==1 || rInfo.numFilled ==2);
          if (rInfo.numFilled ==2)
          {
             if (xs==0.0 && xe==0.0)
             {
                return false;
             }
          }
       }
       else
       {
          // fill doesn't fit into grid
          return false;
       }

       it++;
    }

    return true;
}

bool IsValidHarpedStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry)
{
    StrandIndexType ns =  pGirderEntry->GetNumHarpedStrandCoordinates();

    CDirectStrandFillCollection::const_iterator it    = pFill->begin();
    CDirectStrandFillCollection::const_iterator itend = pFill->end();

    while(it != itend)
    {
       const CDirectStrandFillInfo& rInfo = *it;
       if (rInfo.permStrandGridIdx < ns)
       {
          Float64 xs, xe, xh, ys, ye, yh;
          pGirderEntry->GetHarpedStrandCoordinates(rInfo.permStrandGridIdx, &xs, &ys, &xh, &yh, &xe, &ye);
          ATLASSERT(rInfo.numFilled ==1 || rInfo.numFilled ==2);
          if (rInfo.numFilled ==2)
          {
             if (xs==0.0 && xh==0.0 && xe==0.0)
             {
                return false; // can only fill 1
             }
          }
       }
       else
       {
          // fill doesn't fit into grid
          return false;
       }

       it++;
    }

    return true;
}

bool IsValidTemporaryStrandFill(const CDirectStrandFillCollection* pFill, const GirderLibraryEntry* pGirderEntry)
{
    StrandIndexType ns =  pGirderEntry->GetNumTemporaryStrandCoordinates();

    CDirectStrandFillCollection::const_iterator it    = pFill->begin();
    CDirectStrandFillCollection::const_iterator itend = pFill->end();

    while(it != itend)
    {
       const CDirectStrandFillInfo& rInfo = *it;
       if (rInfo.permStrandGridIdx < ns)
       {
          Float64 xs, xe, ys, ye;
          pGirderEntry->GetTemporaryStrandCoordinates(rInfo.permStrandGridIdx, &xs, &ys, &xe, &ye);
          ATLASSERT(rInfo.numFilled ==1 || rInfo.numFilled ==2);
          if (rInfo.numFilled ==2)
          {
             if (xs==0.0 && xe==0.0)
             {
                return false;
             }
          }
       }
       else
       {
          // fill doesn't fit into grid
          return false;
       }

       it++;
    }

    return true;
}

bool CProjectAgentImp::HasUserLoad(const CGirderKey& girderKey,UserLoads::LoadCase lcType) const
{
   return m_LoadManager.HasUserLoad(girderKey,lcType);
}

void CProjectAgentImp::UpdateHaulTruck(const COldHaulTruck* pOldHaulTruck)
{
   // The spec library that is used with this file was stored in an older format.
   // The haul truck definition was part of the spec. We now have a Haul Truck library
   // that has multiple haul truck definitions. We have to update the bridge model
   // so that each segment references a haul truck library entry

   if ( pOldHaulTruck->m_TruckRollStiffnessMethod == ROLLSTIFFNESS_LUMPSUM )
   {
      // the truck roll stiffness was specified directly...

      // first see if an entry in the Haul Truck Library matches the old haul truck
      HaulTruckLibrary* pHaulTruckLibrary = GetHaulTruckLibrary();
      const HaulTruckLibraryEntry* pEntry = FindHaulTruckLibraryEntry(pOldHaulTruck);
      if ( pEntry == nullptr )
      {
         // Nope... create a new entry
         std::_tstring strName = pHaulTruckLibrary->GetUniqueEntryName(_T("Old Haul Truck -"));
         VERIFY(pHaulTruckLibrary->NewEntry(strName.c_str()));
         pEntry = (const HaulTruckLibraryEntry*)pHaulTruckLibrary->FindEntry(strName.c_str());
         HaulTruckLibraryEntry* pncEntry = const_cast<HaulTruckLibraryEntry*>(pEntry);
         pOldHaulTruck->InitEntry(pncEntry);
      }

      ATLASSERT(pEntry != nullptr);
      std::_tstring strName = pEntry->GetName();

      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
            {
               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               pSegment->HandlingData.HaulTruckName = strName;

               const HaulTruckLibraryEntry* pHaulTruckEntry;
               use_library_entry(&m_LibObserver,pSegment->HandlingData.HaulTruckName,&pHaulTruckEntry,*pHaulTruckLibrary);
               pSegment->HandlingData.pHaulTruckLibraryEntry = pHaulTruckEntry;
            }
         }
      }
   }
   else
   {
      // truck roll stiffness is a function of the girder weight
      HaulTruckLibrary* pHaulTruckLibrary = GetHaulTruckLibrary();
      GET_IFACE(ISectionProperties,pSectProps);
      GroupIndexType nGroups = m_BridgeDescription.GetGirderGroupCount();
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         CGirderGroupData* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
         {
            CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
            SegmentIndexType nSegments = pGirder->GetSegmentCount();
            for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
            {
               CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);
               Float64 W = pSectProps->GetSegmentWeight(segmentKey);
               int nAxles = int(W / pOldHaulTruck->m_AxleWeightLimit) + 1;
               Float64 ktheta = Max(nAxles * pOldHaulTruck->m_AxleStiffness, pOldHaulTruck->m_MinRollStiffness);

               const HaulTruckLibraryEntry* pEntry = FindHaulTruckLibraryEntry(ktheta,pOldHaulTruck);
               if ( pEntry == nullptr )
               {
                  // Nope... create a new entry
                  std::_tstring strName = pHaulTruckLibrary->GetUniqueEntryName(_T("Old Haul Truck-"));
                  VERIFY(pHaulTruckLibrary->NewEntry(strName.c_str()));
                  pEntry = (const HaulTruckLibraryEntry*)pHaulTruckLibrary->FindEntry(strName.c_str());
                  HaulTruckLibraryEntry* pncEntry = const_cast<HaulTruckLibraryEntry*>(pEntry);
                  pOldHaulTruck->InitEntry(ktheta,pncEntry);
               }

               ATLASSERT(pEntry != nullptr);
               std::_tstring strName = pEntry->GetName();

               CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
               pSegment->HandlingData.HaulTruckName = strName;
               const HaulTruckLibraryEntry* pHaulTruckEntry;
               use_library_entry(&m_LibObserver,pSegment->HandlingData.HaulTruckName,&pHaulTruckEntry,*pHaulTruckLibrary);
               pSegment->HandlingData.pHaulTruckLibraryEntry = pHaulTruckEntry;
            }
         }
      }
   }
}

const HaulTruckLibraryEntry* CProjectAgentImp::FindHaulTruckLibraryEntry(const COldHaulTruck* pOldHaulTruck)
{
   HaulTruckLibrary* pLib = GetHaulTruckLibrary();
   IndexType nEntries = pLib->GetCount();
   std::vector<std::_tstring> vKeys;
   pLib->KeyList(vKeys);
   for ( IndexType entryIdx = 0; entryIdx < nEntries; entryIdx++ )
   {
      const HaulTruckLibraryEntry* pEntry = (const HaulTruckLibraryEntry*)pLib->FindEntry(vKeys[entryIdx].c_str());
      if ( pOldHaulTruck->IsEqual(pEntry) )
      {
         return pEntry;
      }
   }

   return nullptr;
}

const HaulTruckLibraryEntry* CProjectAgentImp::FindHaulTruckLibraryEntry(Float64 kTheta,const COldHaulTruck* pOldHaulTruck)
{
   HaulTruckLibrary* pLib = GetHaulTruckLibrary();
   IndexType nEntries = pLib->GetCount();
   std::vector<std::_tstring> vKeys;
   pLib->KeyList(vKeys);
   for ( IndexType entryIdx = 0; entryIdx < nEntries; entryIdx++ )
   {
      const HaulTruckLibraryEntry* pEntry = (const HaulTruckLibraryEntry*)pLib->FindEntry(vKeys[entryIdx].c_str());
      if ( pOldHaulTruck->IsEqual(kTheta,pEntry) )
      {
         return pEntry;
      }
   }

   return nullptr;
}

void CProjectAgentImp::UpgradeBearingData()
{
   if (m_BridgeDescription.GetBearingType() == pgsTypes::brtPier) // this is default setting
   {
      CPierData2* pPier = m_BridgeDescription.GetPier(0);

      bool postedMsg(false);
      while (pPier != nullptr && !postedMsg)
      {
         for (Uint32 i = 0; i < 2; i++)
         {
            pgsTypes::PierFaceType face = (pgsTypes::PierFaceType)i;

            const CSpanData2* pSpan = pPier->GetSpan(face); // only 
            if (pSpan)
            {
               const CBearingData2* pbd = pPier->GetBearingData(0, face);
               if (pbd->bNeedsDefaults)
               {
                  // Bearing data was not loaded at start up. Need to tell user that data should be initialized
                  CString strMsg(_T("New Bearing Data at Piers was added in this version of the program. The data was not available when this file was last saved. You may want to investigate the bearing information and make sure it is appropriate for this project."));
                  GET_IFACE(IEAFStatusCenter,pStatusCenter);
                  pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Warning, _T("PGS.Bearings.NewData"), strMsg, PGS::MakeLocation(PGS::InputPart::Bearings)));

                  postedMsg = true;
                  break;
               }
            }
         }

         CSpanData2* pSpan = pPier->GetNextSpan();
         if (pSpan)
         {
            pPier = pSpan->GetNextPier();
         }
         else
         {
            pPier = nullptr;
         }
      }
   }
}
