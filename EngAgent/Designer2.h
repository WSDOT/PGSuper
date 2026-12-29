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

#pragma once

#include <Details.h>

#include <IFace\Artifact.h>
#include <IFace\AnalysisResults.h>
#include <IFace\PrestressForce.h>

#include "StrandDesignTool.h"
#include "ShearDesignTool.h"
#include "DesignCodes.h"
#include "LoadRater.h" // friend so it can access some private functions

class IConcreteStressLimits;

//
// utilty struct for shear design
struct ShearDesignAvs
{
   Float64 VerticalAvS;
   Float64 HorizontalAvS;
   Float64 Vu;
   Float64 Pt1FcBvDv; // 0.1*F'c*bv*dv  for min spacing location
};


// Class for keeping number of strand iterations from bifurcating out of control
class StrandDesignController
{
   static const Int16 MaxDCRS = 3; // Only allow this many decreases from from/to the same state
public:
   StrandDesignController(std::shared_ptr<pgsStrandDesignTool> designTool):
      m_StrandDesignTool(designTool)
   {
      Init(0);
   }

   bool WasSet() const {return m_State!=strsInitial;} // if false, no strands controlled

   StrandIndexType GetNsCurrent()
   {
      return m_CurrentState.m_NsCurrent;
   }

   void Init(StrandIndexType nsCurrent)
   {
      m_State=strsInitial;
      m_CurrentState.m_NsCurrent = nsCurrent;
      m_CurrentState.m_NsPrevious = INVALID_INDEX;
      m_Decreases.clear();
   }

   enum strUpdateResult
   {
      struValueWasSet,  // use pCurrNx for next iteration
      struUpdateFailed, // tried to set the same combination too many times - we are done iterating
      struConverged     // iteration has converged - use pCurrNx 
   };

   // Update current strand attempt - may return a different value if  bifurcation was detected
   strUpdateResult DoUpdate(StrandIndexType nsCurrent,StrandIndexType nsPrevious, StrandIndexType *pCurrNx)
   {
      *pCurrNx = nsCurrent; // unless otherwise

      if (m_State==strsInitial)
      {
         // first time through, just set 
         m_State = strsSetOnce;
         StoreCurrent( nsCurrent, nsPrevious);
         return struValueWasSet;
      }
      else if (m_State==strsSetOnce || m_State==strsSetDecrease)
      {
         // If have set only once before, or previously decreased; just store value
         if (nsCurrent == m_CurrentState.m_NsCurrent)
         {
            return struConverged;
         }
         else
         {
            m_State = nsCurrent > m_CurrentState.m_NsCurrent ? strsSetIncrease : strsSetDecrease;
            StoreCurrent(nsCurrent, nsPrevious);
            return struValueWasSet;
         }
      }
      else if (m_State==strsSetIncrease)
      {
         // Last update was an increase
         if (nsCurrent == m_CurrentState.m_NsCurrent)
         {
            return struConverged;
         }
         else if (nsCurrent > m_CurrentState.m_NsCurrent)
         {
            // allow new increases to go by
            m_State = strsSetIncrease;
            StoreCurrent(nsCurrent, nsPrevious);
            return struValueWasSet;
         }
         else
         {
            // We have a decrease after an increase. This could be a bifurcation
            Int16 nDCRS = ConditionsMatchDecrease(nsCurrent, nsPrevious);
            if (MaxDCRS >= nDCRS)
            {
               // Not bifurcating yet, count decrease and store value
               if (nDCRS == 0)
               {
                  StoreDecrease(nsCurrent, nsPrevious); // first decrease at this level
               }

               m_State = strsSetDecrease;
               StoreCurrent(nsCurrent, nsPrevious);
               return struValueWasSet;
            }
            else // (MaxDCRS < nDCRS)
            {
               // We are bifurcating. Let's try to resolve.
               // First see if there is room between current and previous to set a new strand
               StrandIndexType nxtn = m_StrandDesignTool->GetNextNumPermanentStrands(nsCurrent);
               if (nxtn < m_CurrentState.m_NsCurrent)
               {
                  // We still have decrease, just not as much as before - call ourself
                  // recursively and see if we can resolve to mid-ground. 
                  StrandIndexType newval;
                  strUpdateResult result = DoUpdate(nxtn,  nsPrevious, &newval);
                  *pCurrNx = newval;
                  return result;
               }
               else
               {
                  // No wiggle room - we probably will bifuctate forever.
                  // Assume we have converged on the higher strand value and move onward
                  *pCurrNx = nsPrevious;
                  return struConverged;
               }
            }
         }
      }
      else
      {
         ATLASSERT(0); // bad condition??
         return struUpdateFailed;
      }
   }

private:
   StrandDesignController(); // no default constr

   Int16 ConditionsMatchDecrease(StrandIndexType nsCurrent, StrandIndexType nsPrevious)
   {
      strDesignState local( nsCurrent, nsPrevious);
      DIterator it = std::find(m_Decreases.begin(), m_Decreases.end(), local);
      if (it != m_Decreases.end())
      {
         return ++it->m_RepeatCount;
      }
      else
      {
         return 0;
      }
   }

   void StoreCurrent(StrandIndexType nsCurrent, StrandIndexType nsPrevious)
   {
      m_CurrentState.m_NsCurrent   = nsCurrent;
      m_CurrentState.m_NsPrevious  = nsPrevious;
   }

   void StoreDecrease(StrandIndexType nsCurrent, StrandIndexType nsPrevious)
   {
      // assumption here is that ConditionsMatchDecrease() returned 0 before this call
      strDesignState local( nsCurrent, nsPrevious );
      local.m_RepeatCount = 1;
      m_Decreases.push_front(local);
   }

   enum strState
   {
      strsInitial,
      strsSetOnce,     // have a current value, but no decreases
      strsSetDecrease, // last update stored a decrease
      strsSetIncrease  // last update stored an increase
   };

   strState               m_State; // state we are in

   // currently set values for controlling limit state
   struct strDesignState
   {
      StrandIndexType m_NsCurrent;
      StrandIndexType m_NsPrevious;
      Int16           m_RepeatCount;

      strDesignState():
      m_RepeatCount(0), m_NsCurrent(0), m_NsPrevious(INVALID_INDEX)
      {;}

      strDesignState(StrandIndexType nsCurrent,StrandIndexType nsPrevious):
      m_RepeatCount(0), m_NsCurrent(nsCurrent), m_NsPrevious(nsPrevious)
      {;}

      bool operator == (const strDesignState& rOther) const
      {
         // note that repeat count is not part of operator
         return m_NsCurrent  == rOther.m_NsCurrent  &&
                m_NsPrevious == rOther.m_NsPrevious;
      }
   };

   strDesignState m_CurrentState;

   // List of all decreases
   typedef std::list<strDesignState> DContainer; 
   typedef DContainer::iterator DIterator;

   DContainer m_Decreases;
   std::shared_ptr<pgsStrandDesignTool> m_StrandDesignTool;
};


#define NUM_LEGS  2
#define MAX_ZONES 4

// Structure and function for computing eccentricity envelope. 
//////////////////////////////////////////////////////////////
struct pgsEccEnvelope
{
   // Upper bound (ub) and Lower bound eccentricities
   Float64 m_UbEcc;
   pgsTypes::StressType     m_UbStressType; // stress type (tension or compression) 
   IntervalIndexType        m_UbInterval;   // controlling interval
   pgsTypes::LimitState     m_UbLimitState; // ""          ls
   Float64 m_LbEcc;
   pgsTypes::StressType     m_LbStressType; // stress type (tension or compression) 
   IntervalIndexType        m_LbInterval;   // controlling interval
   pgsTypes::LimitState     m_LbLimitState; // ""          ls

   pgsEccEnvelope():
   m_UbEcc(Float64_Max),
   m_LbEcc(-Float64_Max)
   {;}

   // Functions to save controlling Lb or Ub
   bool SaveControllingUpperBound(Float64 ecc, pgsTypes::StressType type, IntervalIndexType intervalIdx, pgsTypes::LimitState ls)
   {
      if (ecc < m_UbEcc)
      {
         m_UbEcc        = ecc;
         m_UbStressType = type;
         m_UbInterval   = intervalIdx;
         m_UbLimitState = ls;
         return true;
      }
      else
      {
         return false;
      }
   }

   bool SaveControllingLowerBound(Float64 ecc, pgsTypes::StressType type, IntervalIndexType intervalIdx, pgsTypes::LimitState ls)
   {
      if (m_LbEcc < ecc)
      {
         m_LbEcc        = ecc;
         m_LbStressType = type;
         m_LbInterval   = intervalIdx;
         m_LbLimitState = ls;
         return true;
      }
      else
      {
         return false;
      }
   }
};

/*****************************************************************************
CLASS 
   pgsDesigner2

   Encapsulates the design strategy


DESCRIPTION
   Encapsulates the design strategy

LOG
   rab : 12.09.1998 : Created file 
*****************************************************************************/

class pgsDesigner2 : LongReinfShearChecker
{
public:
   pgsDesigner2(std::weak_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID);

   pgsDesigner2(const pgsDesigner2& rOther);

   virtual ~pgsDesigner2();

   pgsDesigner2& operator = (const pgsDesigner2& rOther);

   // Creates a girder check artifact.
   const pgsGirderArtifact* Check(const CGirderKey& girderKey) const;

   // Creates a lifting analysis artifact
   std::shared_ptr<const WBFL::Stability::LiftingCheckArtifact> CheckLifting(const CSegmentKey& segmentKey) const;

   // Creates a hauling analysis artifact
   std::shared_ptr<const pgsHaulingAnalysisArtifact> CheckHauling(const CSegmentKey& segmentKey) const;

   pgsGirderDesignArtifact Design(const CGirderKey& girderKey,const std::vector<arDesignOptions>& DesOptionsColl) const;

   void GetSlabOffsetDetails(const CSegmentKey& segmentKey,const GDRCONFIG* pConfig,SLABOFFSETDETAILS* pSLABOFFSETDETAILS) const;
   Float64 GetSectionGirderOrientationEffect(const pgsPointOfInterest& poi) const;

   pgsEccEnvelope GetEccentricityEnvelope(const pgsPointOfInterest& rpoi,const GDRCONFIG& config) const;

   // Returns a girder check artifact if the girder was already checked, otherwise returns nullptr
   const pgsGirderArtifact* GetGirderArtifact(const CGirderKey& girderKey) const;

   // Returns a lifting analysis artifact if the segment was already checked, otherwise returns nullptr
   std::shared_ptr<const WBFL::Stability::LiftingCheckArtifact> GetLiftingCheckArtifact(const CSegmentKey& segmentKey) const;

   // Returns a hauling analysis artifact if the segment was already checked, otherwise returns nullptr
   std::shared_ptr<const pgsHaulingAnalysisArtifact> GetHaulingAnalysisArtifact(const CSegmentKey& segmentKey) const;

   void GetPrincipalWebStressPointsOfInterest(const CSegmentKey& segmentKey, IntervalIndexType interval, PoiList* pPoiList) const;

   // Performs the flexural stress check for a single stress check task at the specified points of interest
   // without performing the full specification check. The points of interest may span multiple segments.
   // The returned artifacts are in the same order as vPoi. Results are not cached.
   std::vector<pgsFlexuralStressArtifact> CheckFlexuralStresses(const PoiList& vPoi, const StressCheckTask& task) const;

   // Clears all cached artifacts
   void ClearArtifacts();

protected:
   void DoDesign(const CGirderKey& girderKey, const arDesignOptions& options, pgsGirderDesignArtifact& artifact) const;
   void MakeCopy(const pgsDesigner2& rOther);
   void MakeAssignment(const pgsDesigner2& rOther);

private:
   mutable std::map<CGirderKey,std::shared_ptr<pgsGirderArtifact>> m_CheckArtifacts;
   mutable std::map<CSegmentKey,std::shared_ptr<WBFL::Stability::LiftingCheckArtifact>> m_LiftingCheckArtifacts;
   mutable std::map<CSegmentKey,std::shared_ptr<const pgsHaulingAnalysisArtifact>> m_HaulingAnalysisArtifacts;

   std::shared_ptr<const pgsHaulingAnalysisArtifact> CheckHauling(const CSegmentKey& segmentKey, DESIGN_SHARED_LOGFILE DESIGN_LOGFILE) const;

   mutable std::vector<StressCheckTask> m_StressCheckTasks;
   void ConfigureStressCheckTasks(const CSegmentKey& segmentKey) const;

   std::weak_ptr<WBFL::EAF::Broker> m_pBroker;
   inline std::shared_ptr<WBFL::EAF::Broker> GetBroker() const { return m_pBroker.lock(); }

   StatusGroupIDType m_StatusGroupID;

   // ID of the status callbacks we have registered
   StatusCallbackIDType m_scidLiveLoad;
   StatusCallbackIDType m_scidBridgeDescriptionError;

   mutable std::shared_ptr<pgsStrandDesignTool> m_StrandDesignTool;
   mutable pgsShearDesignTool  m_ShearDesignTool;
   mutable pgsDesignCodes      m_DesignerOutcome;

   // This vector holds the critical section location for the
   // segment currently being designed or analyzed. The value in
   // the vector is a pair. The first element is the critical section details
   // the second element is a boolean value indicating if 0.18f'c < vu (LRFD 5.7.3.2 (pre2017: 5.8.3.2))
   // and therefore a strut-and-tie analysis is required between the Face of Support
   // and the critical section
   mutable std::vector<std::pair<CRITSECTDETAILS,bool>> m_CriticalSections;

   // defines the start and end of support zones
   // support zones are located between the CLBrg and the face of support
   // or the end of an end segment and the face of support
   struct SUPPORTZONE
   {
      Float64 Start;
      Float64 End;
      PierIndexType PierIdx;
      pgsTypes::PierFaceType PierFace;
   };
   mutable std::vector<SUPPORTZONE> m_SupportZones;
   void InitSupportZones(const CSegmentKey& segmentKey) const;
   ZoneIndexType GetSupportZoneIndex(const pgsPointOfInterest& poi) const;

   mutable bool m_bShippingDesignIgnoreConfigurationLimits; // ignores unequal cantilevers and clear span requires

   void CheckTendonDetailing(const CGirderKey& girderKey,pgsGirderArtifact* pGirderArtifact) const;
   void CheckTendonStresses(const CGirderKey& girderKey,pgsGirderArtifact* pGirderArtifact) const;
   void CheckStrandStresses(const CSegmentKey& segmentKey,pgsStrandStressArtifact* pArtifact) const;
   void CheckSegmentStressesAtRelease(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig,pgsTypes::StressType type, pgsSegmentArtifact* pSegmentArtifact) const;
   void CheckSegmentStresses(const CSegmentKey& segmentKey,const PoiList& vPoi,const StressCheckTask& task,pgsSegmentArtifact* pSegmentArtifact) const;
   void CheckSegmentStresses(const CSegmentKey& segmentKey,const PoiList& vPoi,const StressCheckTask& task,std::vector<pgsFlexuralStressArtifact>* pArtifacts) const;
   void CheckMomentCapacity(IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,pgsGirderArtifact* pGirderArtifact) const;
   void CheckShear(IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,pgsGirderArtifact* pGirderArtifact) const;
   void CheckShear(bool bDesign,const CSegmentKey&,IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,const GDRCONFIG* pConfig,pgsStirrupCheckArtifact* pStirrupArtifact) const;
   std::shared_ptr<pgsSplittingCheckArtifact> CheckSplittingZone(const CSegmentKey& segmentKey,const GDRCONFIG* pConfig) const;
   void CheckSegmentDetailing(const CSegmentKey& segmentKey,pgsSegmentArtifact* pGdrArtifact) const;
   void CheckStrandSlope(const CSegmentKey& segmentKey,pgsStrandSlopeArtifact* pArtifact) const;
   void CheckHoldDownForce(const CSegmentKey& segmentKey,pgsHoldDownForceArtifact* pArtifact) const;
   void CheckPlantHandlingWeightLimit(const CSegmentKey& segmentKey, pgsPlantHandlingWeightArtifact* pArtifact) const;
   void CheckSegmentStability(const CSegmentKey& segmentKey,pgsSegmentStabilityArtifact* pArtifact) const;
   void CheckDebonding(const CSegmentKey& segmentKey,pgsDebondArtifact* pArtifact) const;
   void CheckPrincipalTensionStressInWebs(const CSegmentKey& segmentKey, pgsPrincipalTensionStressArtifact* pArtifact) const;
   void CheckReinforcementFatigue(const CSegmentKey& segmentKey, pgsReinforcementFatigueArtifact* pArtifact) const;
   void CheckMinimumDeckReinforcement(const CGirderKey& girderKey, pgsGirderArtifact* pGirderArtifact) const;


   void CheckConstructability(const CGirderKey& girderKey,pgsConstructabilityArtifact* pArtifact) const;

   void CheckLiveLoadDeflection(const CGirderKey& girderKey,pgsGirderArtifact* pGdrArtifact) const;

   void CheckHorizontalTensionTie(const CGirderKey& girderKey, pgsGirderArtifact* pGdrArtifact) const;

   // Initialize the design artifact with a first guess of the design variables
   void DesignMidZone(bool bUseCurrentStrands, const arDesignOptions& options,std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignMidZoneInitialStrands(bool bUseCurrentStrands,std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignSlabOffset(std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignMidZoneFinalConcrete(std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignMidZoneAtRelease(const arDesignOptions& options, std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignEndZone(bool firstTime, const arDesignOptions& options, pgsSegmentDesignArtifact& artifact,std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignForShipping(std::shared_ptr<IEAFProgress> pProgress) const;
   bool CheckShippingStressDesign(const CSegmentKey& segmentKey,const GDRCONFIG& config) const;

   void DesignEndZoneHarping(arDesignOptions options, pgsSegmentDesignArtifact& artifact,std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignForLiftingHarping(const arDesignOptions& options, bool bAdjustingAfterShipping,std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignEndZoneHarpingAdjustment(const arDesignOptions& options, std::shared_ptr<IEAFProgress> pProgress) const;
   void GetControllingHarpedEccentricity(IntervalIndexType interval, const GDRCONFIG& config, pgsPointOfInterest* pTopPoi, pgsPointOfInterest* pBotPoi,
                                         Float64* pEccTens, Float64* pEccComp, Float64* pFeTop, Float64* pFeBot, std::shared_ptr<IEAFProgress> pProgress) const;
   bool CheckLiftingStressDesign(const CSegmentKey& segmentKey,const GDRCONFIG& config) const;

   // RefineDesignForAllowableStress only evaluates a sparse "critical section" POI set (ends, transfer
   // length, harp points, midspan) for the sake of iteration speed, which normally captures the true
   // peak service-limit-state stress but is not guaranteed to for every harped-strand geometry. This
   // does one bounded, full-POI-grid re-check of the "at service" (post-erection) compression/tension
   // tasks after design has converged, and returns the concrete strength needed to close any shortfall
   // it finds, or 0 if none is needed. Never loops or restarts the design.
   Float64 CheckFinalConcreteStrengthAgainstFullPoiGrid(const CSegmentKey& segmentKey,const GDRCONFIG& config) const;
   Float64 CheckAllowableStressFullPoiGrid(const StressCheckTask& task,const PoiList& vPoi) const;

   void DesignEndZoneDebonding(bool firstPass, const arDesignOptions& options, pgsSegmentDesignArtifact& artifact, std::shared_ptr<IEAFProgress> pProgress) const;
   std::vector<DebondLevelType> DesignForLiftingDebonding(bool designConcrete, std::shared_ptr<IEAFProgress> pProgress) const;
   std::vector<DebondLevelType> DesignDebondingForLifting(HANDLINGCONFIG& liftConfig, std::shared_ptr<IEAFProgress> pProgress) const;
   std::vector<DebondLevelType> DesignEndZoneReleaseDebonding(std::shared_ptr<IEAFProgress> pProgress,bool bAbortOnFail = true) const;

   void DesignEndZoneReleaseStrength(std::shared_ptr<IEAFProgress> pProgress) const;
   void DesignConcreteRelease(Float64 topStress, Float64 botStress) const;

   void RefineDesignForAllowableStress(std::shared_ptr<IEAFProgress> pProgress) const;
   void RefineDesignForAllowableStress(const StressCheckTask& task,std::shared_ptr<IEAFProgress> pProgress) const;
   void RefineDesignForUltimateMoment(IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,std::shared_ptr<IEAFProgress> pProgress) const;
   pgsPointOfInterest GetControllingFinalMidZonePoi(const CSegmentKey& segmentKey) const;

   // Shear design
   void DesignShear(pgsSegmentDesignArtifact* pArtifact, bool bDoStartFromScratch, bool bDoDesignFlexure) const;

   Float64 GetAvsMin(const pgsPointOfInterest& poi,const SHEARCAPACITYDETAILS& scd) const;

   Float64 GetNormalFrictionForce(const pgsPointOfInterest& poi) const;

   void CreateFlexuralCapacityArtifact(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,const GDRCONFIG& config,bool bPositiveMoment,pgsFlexuralCapacityArtifact* pArtifact) const;
   void CreateFlexuralCapacityArtifact(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,bool bPositiveMoment,pgsFlexuralCapacityArtifact* pArtifact) const;
   void CreateFlexuralCapacityArtifact(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,bool bPositiveMoment,const MOMENTCAPACITYDETAILS* pmcd,const MINMOMENTCAPDETAILS* pmmcd,bool bDesign,pgsFlexuralCapacityArtifact* pArtifact) const;

   // poi based shear checks
   void CreateStirrupCheckAtPoisArtifact(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx, pgsTypes::LimitState limitState, Float64 vu,
                                         Float64 fcSlab,Float64 fcGdr, Float64 fy, bool checkConfinement,const GDRCONFIG* pConfig,
                                         pgsStirrupCheckAtPoisArtifact* pArtifact) const;

   void InitShearCheck(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::LimitState limitState,const GDRCONFIG* pConfig) const;
   bool IsDeepSection( const pgsPointOfInterest& poi) const;
   ZoneIndexType GetCriticalSectionZone(const pgsPointOfInterest& poi,bool bIncludeCS=false) const;
   void CheckStirrupRequirement( const pgsPointOfInterest& poi, const SHEARCAPACITYDETAILS& scd, pgsVerticalShearArtifact* pArtifact ) const;
   void CheckUltimateShearCapacity(pgsTypes::LimitState limitState, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const SHEARCAPACITYDETAILS& scd, Float64 vu, const GDRCONFIG* pConfig, pgsVerticalShearArtifact* pArtifact ) const;
   void CheckHorizontalShear(pgsTypes::LimitState limitState, const pgsPointOfInterest& poi, Float64 vu, Float64 fcSlab,Float64 fcGdr, Float64 fy, const GDRCONFIG* pConfig, pgsHorizontalShearArtifact* pArtifact ) const;

   void ComputeHorizAvs(const pgsPointOfInterest& poi, bool* pIsRoughened, bool* pDoAllStirrupsEngageDeck, const GDRCONFIG* pConfig, pgsHorizontalShearArtifact* pArtifact ) const;

   void CheckFullStirrupDetailing( const pgsPointOfInterest& poi, const pgsVerticalShearArtifact& vertArtifact, 
                                   const SHEARCAPACITYDETAILS& scd, Float64 vu, 
                                   Float64 fcGdr, Float64 fy,
                                   const STIRRUPCONFIG* pConfig,
                                   pgsStirrupDetailArtifact* pArtifact ) const;
public:
   // This function is needed by shear design tool
   void CheckLongReinfShear(const pgsPointOfInterest& poi, 
                            IntervalIndexType intervalIdx,
                            pgsTypes::LimitState limitState,
                            const SHEARCAPACITYDETAILS& scd,
                            const GDRCONFIG* pConfig,
                            pgsLongReinfShearArtifact* pArtifact ) const;
private:


   void CheckConfinement(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig, pgsConfinementCheckArtifact* pArtifact) const;

   DECLARE_DESIGN_LOGFILE;

   // Opens the designer log, if requested and not already open (see DesignLog.h)
   void OpenDesignLog() const;

   bool CollapseZoneData(CShearZoneData zoneData[MAX_ZONES], ZoneIndexType numZones) const;

   void GetBridgeAnalysisType(GirderIndexType gdr,const StressCheckTask& task,pgsTypes::BridgeAnalysisType& batTop,pgsTypes::BridgeAnalysisType& batBottom) const;
   void ComputeConcreteStrength(pgsFlexuralStressArtifact& artifact,pgsTypes::StressLocation stressLocation,const StressCheckTask& task) const;

   // Before the segment is erected, sections with biaxial bending have stress points at the corners of the girder. The stresses at the
   // controlling stress point (ISectionProperties::GetStressCoefficients) are based on vertical bending alone, and the stress at
   // another corner can be more extreme. This method computes the total stress, fLimitState + k*fPretension, at each stress point
   // and finds the stress point with the most extreme stress for the task (most compressive or most tensile).
   // fLimitStateMin and fLimitStateMax are the limit state stresses due to external loads at the controlling stress point.
   // Returns false, and the stresses at the controlling stress point are used, if there is only one stress point, the interval is after
   // erection, the analysis is time-step, or there is post-tensioning.
   // pvfStress is the total stress at each stress point. The stress components at the most extreme stress point are returned in
   // pfLimitState and pfPretension. Indices match ISectionProperties::GetStressPoints.
   bool GetStressPointStresses(const pgsPointOfInterest& poi, const StressCheckTask& task, pgsTypes::LimitState limitState, IntervalIndexType pretensionIntervalIdx, pgsTypes::StressLocation stressLocation,
                               Float64 fLimitStateMin, Float64 fLimitStateMax, Float64 k, Float64 fPosttension, const GDRCONFIG* pConfig,
                               std::vector<Float64>* pvfStress, IndexType* pStressPointIdx, Float64* pfLimitState, Float64* pfPretension) const;

   // Sets the corner points and stresses at the top and bottom of the girder for CalculateAlternativeTensileStressRequirements.
   // vfStressPoint are the stresses at the top and bottom stress points from GetStressPointStresses. If they weren't computed (empty vector),
   // fTop and fBot are used across the width of the girder. Returns true if the stresses are biaxial.
   bool SetAlternativeTensileStressPoints(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 fTop, Float64 fBot, const std::array<std::vector<Float64>, 2>& vfStressPoint, WBFL::GenericBridgeTools::AlternativeTensileStressInput* pRequirements) const;

   void GetEndZoneMinMaxRawStresses(const CSegmentKey& segmentKey,const WBFL::Stability::LiftingResults& liftingResults,const HANDLINGCONFIG& liftConfig,Float64* pftop, Float64* pfbot, Float64* ptop_loc,Float64* pbot_loc) const;

   void GetShearPointsOfInterest(bool bDesign, const CSegmentKey& segmentKey, pgsTypes::LimitState limitState, IntervalIndexType intervalIdx, PoiList& vPoi) const;

   friend pgsLoadRater;

   void DumpLiftingArtifact(const WBFL::Stability::LiftingStabilityProblem* pStabilityProblem,std::shared_ptr<const WBFL::Stability::LiftingCheckArtifact> artifact,WBFL::Debug::LogContext& os) const;
};
