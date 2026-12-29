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

#include <IFace/Project.h>
#include <PsgLib/LiveLoadLibraryEntry.h>
#include <PsgLib/RatingLibraryEntry.h>
#include <PsgLib/SpecLibraryEntry.h>
#include <LRFD/ILiveLoadDistributionFactor.h>
#include <MathEx.h>

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>

// The input of the project agent that doesn't have a class of its own in PgsExt or psgLib (such as the bridge description, the
// alignment and the load factors). Each struct is one subject, and one part of the project's input: a change is found by comparing
// it with a copy from before the edit, and Undo puts the copy back. That is why each of them must compare all of its data.
//
// The files don't know these structs. CProjectAgentImp writes the values under the names, and in the order, of the file format.

/// Names and comments. They aren't used in calculations.
struct ProjectProperties
{
   std::_tstring BridgeName;
   std::_tstring BridgeID;
   std::_tstring JobNumber;
   std::_tstring Engineer;
   std::_tstring Company;
   std::_tstring Comments;

   bool operator==(const ProjectProperties&) const = default;
};

struct ProjectEnvironment
{
   pgsTypes::ExposureCondition ExposureCondition{};
   pgsTypes::ClimateCondition ClimateCondition{};
   Float64 RelHumidity = 0; ///< percent

   bool operator==(const ProjectEnvironment&) const = default;
};

/// The project criteria, and the options for how they are used
struct ProjectSpecification
{
   std::_tstring Name;
   const SpecLibraryEntry* pEntry = nullptr; ///< the library entry with that name; its use count is kept by the agent
   pgsTypes::AnalysisType AnalysisType{};
   WBFL::LRFD::RangeOfApplicabilityAction RangeOfApplicabilityAction{};
   bool bIgnoreEffectiveFlangeWidthLimits = false;

   bool operator==(const ProjectSpecification&) const = default;
};

struct ProjectRating
{
   struct TensionStressParams
   {
      Float64 coefficient = 0;
      bool bLimitStress = false;
      Float64 fMax = 0; ///< only used if bLimitStress is true

      TensionStressParams() = default;
      TensionStressParams(Float64 a, bool b, Float64 c) : coefficient(a), bLimitStress(b), fMax(c) {}

      bool operator==(const TensionStressParams& other) const
      {
         return IsEqual(coefficient, other.coefficient) && bLimitStress == other.bLimitStress && (!bLimitStress || IsEqual(fMax, other.fMax));
      }
   };

   template <class T> using ByLimitState = std::array<T, pgsTypes::LimitStateCount>;
   template <class T> using ByRatingType = std::array<T, pgsTypes::lrLoadRatingTypeCount>;

   std::_tstring Name;
   const RatingLibraryEntry* pEntry = nullptr; ///< the library entry with that name; its use count is kept by the agent
   bool bExcludeLegalLoadLaneLoading = false;
   bool bIncludePedestrianLiveLoad = false;
   pgsTypes::SpecialPermitType SpecialPermitType{};
   Float64 SystemFactorFlexure = 0;
   Float64 SystemFactorShear = 0;

   // Load factors. The arrays have all limit states, not only those of load rating: earlier versions of PGSuper stored data beyond
   // the end of smaller arrays.
   ByLimitState<Float64> gDC{};
   ByLimitState<Float64> gDW{};
   ByLimitState<Float64> gCR{};
   ByLimitState<Float64> gSH{};
   ByLimitState<Float64> gRE{};
   ByLimitState<Float64> gPS{};
   ByLimitState<Float64> gLL{};

   ByRatingType<TensionStressParams> AllowableTensileStress;
   ByRatingType<bool> bCheckYieldStress{};
   ByRatingType<bool> bRateForStress{};
   ByRatingType<bool> bRateForShear{};
   ByRatingType<bool> bEnableRating{};
   Int16 ADTT = 0; ///< less than 0 = unknown
   Float64 AllowableYieldStressCoefficient = 0; ///< fr <= x*fy for the Service I permit rating

   bool operator==(const ProjectRating&) const = default;
};

struct ProjectLiveLoads
{
   struct LiveLoadSelection
   {
      std::_tstring EntryName;
      const LiveLoadLibraryEntry* pEntry = nullptr; ///< nullptr if this is a live load of the program, such as HL-93

      /// Two live loads of the program are equal, because this is used to find a library entry in the selected live loads
      bool operator==(const LiveLoadSelection& other) const { return pEntry == other.pEntry; }
      bool operator<(const LiveLoadSelection& other) const { return EntryName < other.EntryName; }
   };
   using LiveLoadSelectionContainer = std::set<LiveLoadSelection>;

   template <class T> using ByLiveLoadType = std::array<T, pgsTypes::lltLiveLoadTypeCount>;

   ByLiveLoadType<LiveLoadSelectionContainer> SelectedLiveLoads;
   ByLiveLoadType<Float64> TruckImpact{};
   ByLiveLoadType<Float64> LaneImpact{};
   std::array<ILiveLoads::PedestrianLoadApplicationType, 3> PedestrianLoadApplicationType{}; ///< only lltDesign, lltPermit and lltFatigue
   std::vector<std::_tstring> ReservedLiveLoads; ///< names that library entries can't have: those of the program's live loads

   bool operator==(const ProjectLiveLoads& other) const
   {
      // by name too, because all live loads of the program have the same entry, nullptr
      const auto isSame = [](const LiveLoadSelection& a, const LiveLoadSelection& b) { return a.EntryName == b.EntryName && a.pEntry == b.pEntry; };
      const auto areSame = [&](const LiveLoadSelectionContainer& a, const LiveLoadSelectionContainer& b) { return std::equal(a.begin(), a.end(), b.begin(), b.end(), isSame); };
      return std::equal(SelectedLiveLoads.begin(), SelectedLiveLoads.end(), other.SelectedLiveLoads.begin(), areSame)
         && TruckImpact == other.TruckImpact
         && LaneImpact == other.LaneImpact
         && PedestrianLoadApplicationType == other.PedestrianLoadApplicationType
         && ReservedLiveLoads == other.ReservedLiveLoads;
   }
};

struct ProjectLoadModifiers
{
   ILoadModifiers::Level DuctilityLevel{};
   ILoadModifiers::Level ImportanceLevel{};
   ILoadModifiers::Level RedundancyLevel{};
   Float64 DuctilityFactor = 1;
   Float64 ImportanceFactor = 1;
   Float64 RedundancyFactor = 1;

   bool operator==(const ProjectLoadModifiers&) const = default;
};

struct ProjectLosses
{
   // if true, the time-step analysis ignores the effect
   bool bIgnoreCreepEffects = false;
   bool bIgnoreShrinkageEffects = false;
   bool bIgnoreRelaxationEffects = false;

   bool bGeneralLumpSum = false; ///< if true, these losses are used and the loss method of the project criteria isn't
   Float64 BeforeXferLosses = 0;
   Float64 AfterXferLosses = 0;
   Float64 LiftingLosses = 0;
   Float64 ShippingLosses = 0;
   Float64 BeforeTempStrandRemovalLosses = 0;
   Float64 AfterTempStrandRemovalLosses = 0;
   Float64 AfterDeckPlacementLosses = 0;
   Float64 AfterSIDLLosses = 0;
   Float64 FinalLosses = 0;

   // post-tensioned tendons
   Float64 Dset_PT = 0;
   Float64 WobbleFriction_PT = 0;
   Float64 FrictionCoefficient_PT = 0;

   // post-tensioned temporary top strands
   Float64 Dset_TTS = 0;
   Float64 WobbleFriction_TTS = 0;
   Float64 FrictionCoefficient_TTS = 0;

   bool operator==(const ProjectLosses&) const = default;
};
