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
#include <IFace\PrestressForce.h>
#include <IFace\Bridge.h>

namespace WBFL { namespace EAF { class Broker; }; };

/*****************************************************************************
CLASS 
   pgsMomentCapacityEngineer

   Encapsulates the computations of moment capacities


DESCRIPTION
   Encapsulates the computations of moment capacities

LOG
   rab : 12.10.1998 : Created file
*****************************************************************************/

class pgsMomentCapacityEngineer
{
public:
   pgsMomentCapacityEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID);
   ~pgsMomentCapacityEngineer();

   pgsMomentCapacityEngineer(const pgsMomentCapacityEngineer& other) = delete;
   pgsMomentCapacityEngineer& operator=(const pgsMomentCapacityEngineer& other) = delete;

   void SetBroker(std::shared_ptr<WBFL::EAF::Broker> pBroker);
   void SetStatusGroupID(StatusGroupIDType statusGroupID);

   Float64 GetMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig = nullptr) const;
   std::vector<Float64> GetMomentCapacity(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment, const GDRCONFIG* pConfig = nullptr) const;
   const MOMENTCAPACITYDETAILS* GetMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig = nullptr) const;
   std::vector<const MOMENTCAPACITYDETAILS*> GetMomentCapacityDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment, const GDRCONFIG* pConfig = nullptr) const;

   Float64 GetCrackingMoment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   const CRACKINGMOMENTDETAILS* GetCrackingMomentDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   void GetCrackingMomentDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG& config, bool bPositiveMoment, CRACKINGMOMENTDETAILS* pcmd) const;

   Float64 GetMinMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   const MINMOMENTCAPDETAILS* GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   void GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG& config, bool bPositiveMoment, MINMOMENTCAPDETAILS* pmmcd) const;
   std::vector<const MINMOMENTCAPDETAILS*> GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const;
   std::vector<const CRACKINGMOMENTDETAILS*> GetCrackingMomentDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const;
   std::vector<Float64> GetCrackingMoment(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const;
   std::vector<Float64> GetMinMomentCapacity(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const;

   Float64 GetIcr(const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   const CRACKEDSECTIONDETAILS* GetCrackedSectionDetails(const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   std::vector<const CRACKEDSECTIONDETAILS*> GetCrackedSectionDetails(const PoiList& vPoi, bool bPositiveMoment) const;

private:
   //------------------------------------------------------------------------
   void ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,MINMOMENTCAPDETAILS* pmmcd) const;
   void ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const;

   void ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,MINMOMENTCAPDETAILS* pmmcd) const;
   void ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const;

   void AnalyzeCrackedSection(const pgsPointOfInterest& poi,bool bPositiveMoment,CRACKEDSECTIONDETAILS* pCSD) const;

   bool IsDiaphragmConfined(const pgsPointOfInterest& poi) const;

   /// @brief Adds a shape made of one material to the section. The parts of a composite shape are added one by one
   void ModelShape(WBFL::RCSection::GeneralSection& section, IShape* pShape, std::shared_ptr<const WBFL::Materials::StressStrainModel> material, std::shared_ptr<const WBFL::Geometry::Plane3d> initialStrain, bool bIsVoid) const;

private:
   std::weak_ptr<WBFL::EAF::Broker> m_pBroker; // weak, because the EngAgent has old engineers deleted by another thread, maybe after the broker is gone
   std::shared_ptr<WBFL::EAF::Broker> GetBroker() const { return m_pBroker.lock(); }
   StatusGroupIDType m_StatusGroupID;
   StatusCallbackIDType m_scidMomentCapacity;

   class pgsBondTool
   {
   public:
      pgsBondTool(std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,const GDRCONFIG* pConfig=nullptr);

      const pgsPointOfInterest& GetPOI() const { return m_Poi; }

      Float64 GetTransferLengthFactor(StrandIndexType strandIdx, pgsTypes::StrandType strandType) const;
      Float64 GetDevelopmentLengthFactor(StrandIndexType strandIdx,pgsTypes::StrandType strandType) const;

      // returns true if the strand has any bonding (eg, the poi is beyond the debond point)
      bool IsDebonded(StrandIndexType strandIdx,pgsTypes::StrandType strandType) const;
      
   private:
      std::shared_ptr<WBFL::EAF::Broker> m_pBroker;

      pgsPointOfInterest m_Poi;
      pgsPointOfInterest m_PoiMidSpan;
      const GDRCONFIG* m_pConfig;
      Float64 m_GirderLength;
      Float64 m_DistFromStart;
      bool m_bNearMidSpan;
   };

   // This can all be virtual methods so they can be overridden by specialized engineers
   /// @brief Creates the stress-strain model for a strand
   /// @return The model and a flag that is true if the stress in the strand is reduced because it isn't fully developed
   std::pair<std::shared_ptr<const WBFL::Materials::StressStrainModel>, bool> CreateStrandMaterial(const CSegmentKey& segmentKey, const pgsBondTool& bondTool, pgsTypes::StrandType strandType, StrandIndexType strandIdx) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateSegmentTendonMaterial(const CSegmentKey& segmentKey) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateGirderTendonMaterial(const CGirderKey& girderKey) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateGirderMaterial(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateGirderRebarMaterial(const pgsPointOfInterest& poi) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateSlabMaterial(IntervalIndexType intervalIdx) const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateSlabRebarMaterial() const;
   std::shared_ptr<const WBFL::Materials::StressStrainModel> CreateLongitudinalJointMaterial(IntervalIndexType intervalIdx) const;

   void ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const MOMENTCAPACITYDETAILS* pmcd,const CRACKINGMOMENTDETAILS* pcmd,MINMOMENTCAPDETAILS* pmmcd) const;
   void ComputeCrackingMoment(IntervalIndexType intervalIdx,const GDRCONFIG& config,const pgsPointOfInterest& poi,Float64 fcpe,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const;
   void ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,Float64 fcpe,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const;

   Float64 GetNonCompositeDeadLoadMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const GDRCONFIG* pConfig=nullptr) const;
   Float64 GetModulusOfRupture(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const GDRCONFIG* pConfig=nullptr) const;
   void GetSectionProperties(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,Float64* pSb,Float64* pSbc) const;
   void GetSectionProperties(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,Float64* pSb,Float64* pSbc) const;
   void ComputeCrackingMoment(Float64 g1,Float64 g2,Float64 g3,Float64 fr,Float64 fcpe,Float64 Mdnc,Float64 Sb,Float64 Sbc,CRACKINGMOMENTDETAILS* pcmd) const;
   void GetCrackingMomentFactors(bool bPositiveMoment,Float64* pG1,Float64* pG2,Float64* pG3) const;
   Float64 GetPretensionStressForFcpe(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation stressLocation, const GDRCONFIG* pConfig) const;

   std::vector<Float64> GetStrandInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig) const;
   std::vector<Float64> GetSegmentTendonInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const;
   std::vector<Float64> GetGirderTendonInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const;

   // Get the plane of initial strain in the concrete. Returns nullptr if there isn't an initial strain to account for
   std::shared_ptr<const WBFL::Geometry::Plane3d> GetGirderInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig) const;
   std::shared_ptr<const WBFL::Geometry::Plane3d> GetDeckInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Dslab, Float64 Dhaunch, bool bPositiveMoment) const;

   /// @brief The section to analyze, and what is needed to know about it to set up the analysis
   struct CapacityProblem
   {
      std::shared_ptr<const WBFL::RCSection::GeneralSection> Section; ///< nullptr if there isn't any concrete at the location
      WBFL::Geometry::Point2d CompressionPoint; ///< Location of the extreme compression face
      Float64 CompressionStrainLimit{ 0.0 }; ///< Compression strain limit for upper-most piece of concrete (typically the deck)
      Float64 DepthToExtremeTensionLayer{ 0.0 }; ///< Depth from top of section to extreme layer of tensile reinforcement
      IndexType GirderShapeIndex{ INVALID_INDEX };
      IndexType DeckShapeIndex{ INVALID_INDEX };
      IndexType ExtremeTensionLayerIndex{ INVALID_INDEX }; ///< Index of the shape for the extreme tension reinforcement
      Float64 Height{ 0.0 }; ///< Overall height of section
      Float64 HaunchDepth{ 0.0 }; ///< Haunch build up that is modeled
      bool bDevelopmentLengthReducedStress{ false }; ///< Indicates if the stress in the reinforcement is reduced because of lack of full development length
   };
   CapacityProblem BuildCapacityProblem(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig, const pgsBondTool& bondTool, bool bPositiveMoment) const;

   pgsPointOfInterest GetEquivalentPointOfInterest(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const;

   // Moment capacity can be computed for every interval, however we are only supporting
   // it being computed at the interval when the deck becomes composite
   // index 0 = Moment Type (Positive = 0, Negative = 1)
   using MomentCapacityDetailsContainer = std::map<PoiIDType, MOMENTCAPACITYDETAILS>;
   MOMENTCAPACITYDETAILS ComputeMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig) const;
   const MOMENTCAPACITYDETAILS* ValidateMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment,const GDRCONFIG* pConfig) const;
   const MOMENTCAPACITYDETAILS* GetCachedMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment,const GDRCONFIG* pConfig) const;
   const MOMENTCAPACITYDETAILS* GetStoredMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const MomentCapacityDetailsContainer& container) const;
   const MOMENTCAPACITYDETAILS* StoreMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const MOMENTCAPACITYDETAILS& mcd, MomentCapacityDetailsContainer& container) const;

   mutable MOMENTCAPACITYDETAILS m_InvalidPoiMomentCapacity; // used to store moment capacity results for the last poi with id of INVALID_ID
   mutable std::array<MomentCapacityDetailsContainer, 2> m_NonCompositeMomentCapacity;
   mutable std::array<MomentCapacityDetailsContainer, 2> m_CompositeMomentCapacity;
   void InvalidateMomentCapacity();

   using CrackingMomentContainer = std::map<PoiIDType, CRACKINGMOMENTDETAILS>;
   std::array<CrackingMomentContainer, 2> m_NonCompositeCrackingMoment;
   std::array<CrackingMomentContainer, 2> m_CompositeCrackingMoment;
   const CRACKINGMOMENTDETAILS* ValidateCrackingMoments(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   void InvalidateCrackingMoments();

   // index 0 = Moment Type (Positive = 0, Negative = 1)
   mutable std::array<std::map<PoiIDType, MINMOMENTCAPDETAILS>, 2> m_NonCompositeMinMomentCapacity;
   mutable std::array<std::map<PoiIDType, MINMOMENTCAPDETAILS>, 2> m_CompositeMinMomentCapacity;
   const MINMOMENTCAPDETAILS* ValidateMinMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   void InvalidateMinMomentCapacity();

   using CrackedSectionDetailsContainer = std::map<PoiIDType, CRACKEDSECTIONDETAILS>;
   mutable std::array<CrackedSectionDetailsContainer, 2> m_CrackedSectionDetails; // 0 = positive moment, 1 = negative moment
   const CRACKEDSECTIONDETAILS* ValidateCrackedSectionDetails(const pgsPointOfInterest& poi, bool bPositiveMoment) const;
   void InvalidateCrackedSectionDetails();

   // Temporary Moment Capacity (idx 0 = positive moment, idx 1 = negative moment)
   // This is a cache of moment capacities computed based on a supplied GDRCONFIG (m_TempGirderConfig) and not the
   // current state of input. These moment capacities are usually cached for speed during design.
   mutable GDRCONFIG m_TempGirderConfig;
   mutable std::array<MomentCapacityDetailsContainer, 2> m_TempNonCompositeMomentCapacity;
   mutable std::array<MomentCapacityDetailsContainer, 2> m_TempCompositeMomentCapacity;

   private:
};
