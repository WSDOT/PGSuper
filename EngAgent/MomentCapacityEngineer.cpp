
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

#include "StdAfx.h"
#include <System\Logger.h>
#include <chrono>
#include "EngAgent.h"
#include "MomentCapacityEngineer.h"
#include <PGSuperException.h>

#include <EAF/AutoProgress.h>

#include <IFace\Bridge.h>
#include <IFace\AnalysisResults.h>
#include <IFace\MomentCapacity.h>
#include <IFace\PrestressForce.h>
#include <IFace\Project.h>
#include <EAF/EAFStatusCenter.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\ResistanceFactors.h>
#include <IFace\Intervals.h>
#include <IFace\DocumentType.h>
#include <IFace/Limits.h>
#include <IFace/PointOfInterest.h>

#include <PgsExt\statusitem.h>
#include <PsgLib\GirderLabel.h>
#include <PsgLib\BridgeDescription2.h>
#include <PgsExt\DevelopmentLength.h>

#include <psgLib/SpecLibraryEntry.h>
#include <psgLib/SpecificationCriteria.h>
#include <psgLib/MomentCapacityCriteria.h>
#include <psgLib/LimitStateConcreteStrengthCriteria.h>

#include <LRFD\ConcreteUtil.h>

#include <Materials/PCIUHPCModel.h>
#include <Materials/PSPowerFormulaModel.h>
#include <Materials/RebarModel.h>
#include <Materials/UHPCModel.h>
#include <Materials/UnconfinedConcreteModel.h>

#include <RCSection/CrackedSectionSolver.h>
#include <RCSection/MomentCapacitySolver.h>
#include <RCSection/XRCSection.h>
#include "SolverFailureLog.h"

#include <GeomModel/GenericShape.h>
#include <GeomModel/GeomOp2d.h>
#include <GeomModel/Plane3d.h>
#include <GeomModel/Polygon.h>
#include <GeomModel/Primitives.h>
#include <GeomModel/Primitives3d.h>
#include <GeomModel/ShapeProperties.h>

#include <WBFLGeometry/GeomHelpers.h>

#include <algorithm>

// for the diagnostic file dump
#include <initguid.h>
#include <WBFLTools_i.c>
#include <EAF\EAFUIIntegration.h>



using WBFL::RCSection::GeneralSection;
using WBFL::RCSection::MomentCapacitySolution;
using WBFL::RCSection::MomentCapacitySolver;
using WBFL::Materials::StressStrainModel;

namespace
{
   /// @brief Adds a concrete shape to the section. The shape is modeled with a polygon, which is the fastest shape to slice
   /// @param initialStrain Initial strain plane, or nullptr if there isn't an initial strain
   void AddConcreteShape(GeneralSection& section, LPCTSTR strName, IShape* pShape, std::shared_ptr<const StressStrainModel> fgMaterial, std::shared_ptr<const StressStrainModel> bgMaterial, std::shared_ptr<const WBFL::Geometry::Plane3d> initialStrain, bool bPrimaryShape = false)
   {
      CComPtr<IPoint2dCollection> points;
      pShape->get_PolyPoints(&points);

      auto shape = std::make_shared<WBFL::Geometry::Polygon>();
      shape->AddPoints(geomUtil::CreatePointCollection(points));

      if (initialStrain == nullptr) initialStrain = std::make_shared<WBFL::Geometry::Plane3d>(0.0); // every shape has a strain plane so users of the section don't need to deal with a missing one

      section.AddShape(strName, shape, fgMaterial, bgMaterial, initialStrain, 1.0/*unit elongation length*/, bPrimaryShape);
   }

   /// @brief Creates the plane of initial strain for a component with its top at Ytop and its bottom at Ybottom
   std::shared_ptr<const WBFL::Geometry::Plane3d> CreateStrainPlane(Float64 Ytop, Float64 topStrain, Float64 Ybottom, Float64 bottomStrain)
   {
      return std::make_shared<WBFL::Geometry::Plane3d>(WBFL::Geometry::Point3d(0, Ytop, topStrain), WBFL::Geometry::Point3d(-1000, Ybottom, bottomStrain), WBFL::Geometry::Point3d(1000, Ybottom, bottomStrain));
   }

   /// @brief Determines which of the solutions controls the capacity and assigns it to mcd.Controlling
   void DetermineControllingSolution(bool bPositiveMoment, MOMENTCAPACITYDETAILS& mcd)
   {
      // Notes
      // 1. There may be cases where the solution has exceeded the strain limit of one or more of the
      //    materials in the cross section. These are not valid solutions and are not considered
      //    for the controlling condition. An example is Reinforcement Fracture may require the
      //    strain in the UHPC to exceed the crushing strain. In this case, the Reinforcement Fracture
      //    solution is invalid because it cannot physically happen.
      // 2. The solution for a zero capacity case has a zero moment and no slices. A common case is
      //    at the face of a member.
      auto moment = [bPositiveMoment](const std::shared_ptr<const MomentCapacitySolution>& solution)
      {
         bool bIsValid = solution && !solution->GetGeneralSectionSolution()->ExceededStrainLimits();
         return bIsValid ? solution->GetMx() : (bPositiveMoment ? -Float64_Max : Float64_Max);
      };

      Float64 Mn_ConcreteCrushing = moment(mcd.ConcreteCrushingSolution);
      Float64 Mn_GirderCrushing = moment(mcd.UHPCGirderCrushingSolution);
      Float64 Mn_CrackLocalization = moment(mcd.UHPCCrackLocalizationSolution);
      Float64 Mn_ReinforcementFracture = moment(mcd.ReinforcementFractureSolution);

      IndexType controllingIdx = bPositiveMoment ?
         MaxIndex(Mn_ConcreteCrushing, Mn_GirderCrushing, Mn_CrackLocalization, Mn_ReinforcementFracture) :
         MinIndex(Mn_ConcreteCrushing, Mn_GirderCrushing, Mn_CrackLocalization, Mn_ReinforcementFracture);

      mcd.Controlling = MOMENTCAPACITYDETAILS::ControllingType(controllingIdx);
   }

   /// @brief Finds the shape that exceeds the strain limits of its material the most
   /// @return Index of the shape, or INVALID_INDEX if none of the strain limits are exceeded
   IndexType FindMostOverstrainedShape(const WBFL::RCSection::GeneralSectionSolution& solution)
   {
      Float64 max_overstrain_ratio = 0; // (total strain in the slice)/(strain limit)
      IndexType shapeIdx = INVALID_INDEX;

      IndexType nSlices = solution.GetSliceCount();
      for (IndexType sliceIdx = 0; sliceIdx < nSlices; sliceIdx++)
      {
         const auto* pSlice = solution.GetSlice(sliceIdx);
         const auto& fgMaterial = pSlice->GetForegroundMaterial();
         if (!pSlice->ExceededStrainLimit() || fgMaterial == nullptr) continue; // skip voids, they don't have a foreground material

         auto [emin, emax] = fgMaterial->GetStrainLimits();
         ATLASSERT(!IsZero(emin) && !IsZero(emax));
         Float64 overstrain_ratio = Max(pSlice->GetTotalStrain() / emin, pSlice->GetTotalStrain() / emax);
         if (max_overstrain_ratio < overstrain_ratio)
         {
            max_overstrain_ratio = overstrain_ratio;
            shapeIdx = pSlice->GetShapeIndex();
         }
      }

      return shapeIdx;
   }

   constexpr IndexType MaxFailureDetails = 5; ///< Number of failures, of each type of analysis, that have their details logged in a session

   /// @brief Describes an analysis and its location for the log
   std::_tstring DescribeAnalysis(const pgsPointOfInterest& poi, bool bPositiveMoment, IntervalIndexType intervalIdx, IEAFDisplayUnits* pDisplayUnits)
   {
      return std::format(_T("{} moment, {}, {} from the left end of the girder, interval {}, location ID {}"),
         bPositiveMoment ? _T("positive") : _T("negative"),
         SEGMENT_LABEL(poi.GetSegmentKey()),
         (LPCTSTR)FormatDimension(poi.GetDistFromStart(), pDisplayUnits->GetSpanLengthUnit()),
         LABEL_INTERVAL(intervalIdx),
         poi.GetID());
   }
}

pgsMomentCapacityEngineer::pgsMomentCapacityEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID)
{
   ATLASSERT(pBroker != nullptr);

   m_pBroker = pBroker;
   m_StatusGroupID = statusGroupID;
   CREATE_LOGFILE("MomentCapacity");

   GET_IFACE(IEAFStatusCenter, pStatusCenter);
   m_scidMomentCapacity = pStatusCenter->RegisterCallback(std::make_shared<pgsInformationalStatusCallback>(WBFL::EAF::StatusSeverityType::Warning));
}

pgsMomentCapacityEngineer::~pgsMomentCapacityEngineer()
{
   InvalidateMomentCapacity();
   InvalidateCrackedSectionDetails();
   InvalidateMinMomentCapacity();
   InvalidateCrackingMoments();
   CLOSE_LOGFILE;
}

void pgsMomentCapacityEngineer::SetBroker(std::shared_ptr<WBFL::EAF::Broker> pBroker)
{
   m_pBroker = pBroker;
}

void pgsMomentCapacityEngineer::SetStatusGroupID(StatusGroupIDType statusGroupID)
{
   m_StatusGroupID = statusGroupID;

   if (m_scidMomentCapacity == INVALID_ID)
   {
      GET_IFACE(IEAFStatusCenter, pStatusCenter);
      m_scidMomentCapacity = pStatusCenter->RegisterCallback(std::make_shared<pgsInformationalStatusCallback>(WBFL::EAF::StatusSeverityType::Warning));
   }
}

Float64 pgsMomentCapacityEngineer::GetMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   const MOMENTCAPACITYDETAILS* pmcd = GetMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, pConfig);
   return pmcd->Mr;
}

std::vector<Float64> pgsMomentCapacityEngineer::GetMomentCapacity(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   std::vector<Float64> Mr;
   Mr.reserve(vPoi.size());

   const auto vDetails = GetMomentCapacityDetails(intervalIdx, vPoi, bPositiveMoment, pConfig);
   for (const auto& details : vDetails)
   {
      Mr.push_back(details->Mr);
   }

   return Mr;
}

const MOMENTCAPACITYDETAILS* pgsMomentCapacityEngineer::GetMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment,const GDRCONFIG* pConfig) const
{
   const MOMENTCAPACITYDETAILS* pMCD = nullptr;
   if ( pConfig == nullptr )
   {
      if (poi.GetID() == INVALID_ID)
      {
         // compute but don't cache since poiID is the key
         m_InvalidPoiMomentCapacity = ComputeMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig);
         pMCD = &m_InvalidPoiMomentCapacity;
      }
      else
      {
         pMCD = GetCachedMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig);
         if (pMCD == nullptr)
         {
            pMCD = ValidateMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig);
         }
      }
   }
   else
   {
      // Get the current configuration and compare it to the provided one
      // If same, call GetMomentCapacityDetails w/o config.
      GET_IFACE(IBridge, pBridge);
      GDRCONFIG curr_config = pBridge->GetSegmentConfiguration(poi.GetSegmentKey());

      if (poi.GetID() != INVALID_ID && curr_config.IsFlexuralDataEqual(*pConfig))
      {
         pMCD = GetMomentCapacityDetails(intervalIdx, poi, bPositiveMoment);
      }
      else
      {
         // the capacity details for the requested girder configuration is not the same as for the
         // current input... see if it is cached
         pMCD = GetCachedMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig);
         if (pMCD == nullptr)
         {
            // the capacity has not yet been computed for this config, moment type, stage, and poi
            pMCD = ValidateMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig); // compute it
         }
      }
   }

   ATLASSERT(pMCD != nullptr);

   return pMCD;
}

std::vector<const MOMENTCAPACITYDETAILS*> pgsMomentCapacityEngineer::GetMomentCapacityDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   std::vector<const MOMENTCAPACITYDETAILS*> details;
   details.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      const MOMENTCAPACITYDETAILS* pmcd = GetMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, pConfig);
      details.push_back(pmcd);
   }

   return details;
}

std::vector<Float64> pgsMomentCapacityEngineer::GetCrackingMoment(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const
{
   std::vector<Float64> Mcr;
   Mcr.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      Mcr.push_back(GetCrackingMoment(intervalIdx, poi, bPositiveMoment));
   }

   return Mcr;
}

Float64 pgsMomentCapacityEngineer::GetCrackingMoment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   const CRACKINGMOMENTDETAILS* pcmd = GetCrackingMomentDetails(intervalIdx, poi, bPositiveMoment);

   Float64 Mcr = pcmd->Mcr;
   GET_IFACE(ILibrary, pLib);
   GET_IFACE(ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());

   // in LRFD 2nd Edition 2003 Mcr = Sc(fr + fcpe) - Mdnc(Sc/Snc - 1) <= Scfr
   // however there is a typographical error... Mcr should be
   // Mcr = Sc(fr + fcpe) - Mdnc(Sc/Snc - 1) >= Scfr
   // This correction was made in LRFD 3rd Edition 2005.
   // 
   // We are going to use the correct equation from 2nd Edition 2003 forward.
   // The limiting value was removed in LRFD 6th Edition, 2012
   bool bAfter2002 = (WBFL::LRFD::BDSManager::Edition::SecondEditionWith2003Interims <= pSpecEntry->GetSpecificationCriteria().GetEdition() ? true : false);
   bool bBefore2012 = (pSpecEntry->GetSpecificationCriteria().GetEdition() <  WBFL::LRFD::BDSManager::Edition::SixthEdition2012 ? true : false);
   if (bAfter2002 && bBefore2012)
   {
      Mcr = (bPositiveMoment ? Max(pcmd->Mcr, pcmd->McrLimit) : Min(pcmd->Mcr, pcmd->McrLimit));
   }
   else
   {
      Mcr = pcmd->Mcr;
   }

   return Mcr;
}

const CRACKINGMOMENTDETAILS* pgsMomentCapacityEngineer::GetCrackingMomentDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   ATLASSERT(poi.GetID() != INVALID_ID);

   return ValidateCrackingMoments(intervalIdx, poi, bPositiveMoment);
}

void pgsMomentCapacityEngineer::GetCrackingMomentDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG& config, bool bPositiveMoment, CRACKINGMOMENTDETAILS* pcmd) const
{
   // Get the current configuration and compare it to the provided one
   // If same, call GetMomentCapacityDetails w/o config.
   GET_IFACE(IBridge, pBridge);

   const CSegmentKey& segmentKey = poi.GetSegmentKey();
   ATLASSERT(config.SegmentKey.IsEqual(segmentKey));

   GDRCONFIG curr_config = pBridge->GetSegmentConfiguration(segmentKey);
   if (poi.GetID() != INVALID_ID && curr_config.IsFlexuralDataEqual(config))
   {
      *pcmd = *GetCrackingMomentDetails(intervalIdx, poi, bPositiveMoment);
   }
   else
   {
      ComputeCrackingMoment(intervalIdx, poi, config, bPositiveMoment, pcmd);
   }
}

std::vector<Float64> pgsMomentCapacityEngineer::GetMinMomentCapacity(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const
{
   std::vector<Float64> Mmin;
   Mmin.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      Mmin.push_back(GetMinMomentCapacity(intervalIdx, poi, bPositiveMoment));
   }

   return Mmin;
}

Float64 pgsMomentCapacityEngineer::GetMinMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   const MINMOMENTCAPDETAILS* pmmcd = GetMinMomentCapacityDetails(intervalIdx, poi, bPositiveMoment);
   return pmmcd->MrMin;
}

const MINMOMENTCAPDETAILS* pgsMomentCapacityEngineer::GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   return ValidateMinMomentCapacity(intervalIdx, poi, bPositiveMoment);
}

void pgsMomentCapacityEngineer::GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG& config, bool bPositiveMoment, MINMOMENTCAPDETAILS* pmmcd) const
{
   // Get the current configuration and compare it to the provided one
   // If same, call GetMomentCapacityDetails w/o config.
   GET_IFACE(IBridge, pBridge);
   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GDRCONFIG curr_config = pBridge->GetSegmentConfiguration(segmentKey);
   if (poi.GetID() != INVALID_ID && curr_config.IsFlexuralDataEqual(config))
   {
      *pmmcd = *GetMinMomentCapacityDetails(intervalIdx, poi, bPositiveMoment);
   }
   else
   {
      ComputeMinMomentCapacity(intervalIdx, poi, config, bPositiveMoment, pmmcd);
   }
}

std::vector<const MINMOMENTCAPDETAILS*> pgsMomentCapacityEngineer::GetMinMomentCapacityDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const
{
   std::vector<const MINMOMENTCAPDETAILS*> details;
   details.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      const MINMOMENTCAPDETAILS* pmmcd = GetMinMomentCapacityDetails(intervalIdx, poi, bPositiveMoment);
      details.push_back(pmmcd);
   }

   return details;
}

std::vector<const CRACKINGMOMENTDETAILS*> pgsMomentCapacityEngineer::GetCrackingMomentDetails(IntervalIndexType intervalIdx, const PoiList& vPoi, bool bPositiveMoment) const
{
   std::vector<const CRACKINGMOMENTDETAILS*> details;
   details.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      const CRACKINGMOMENTDETAILS* pcmd = GetCrackingMomentDetails(intervalIdx, poi, bPositiveMoment);
      details.push_back(pcmd);
   }

   return details;
}

Float64 pgsMomentCapacityEngineer::GetIcr(const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   const CRACKEDSECTIONDETAILS* pCSD = GetCrackedSectionDetails(poi, bPositiveMoment);
   return pCSD->Icr;
}

const CRACKEDSECTIONDETAILS* pgsMomentCapacityEngineer::GetCrackedSectionDetails(const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   return ValidateCrackedSectionDetails(poi, bPositiveMoment);
}

std::vector<const CRACKEDSECTIONDETAILS*> pgsMomentCapacityEngineer::GetCrackedSectionDetails(const PoiList& vPoi, bool bPositiveMoment) const
{
   std::vector<const CRACKEDSECTIONDETAILS*> details;
   details.reserve(vPoi.size());
   for (const pgsPointOfInterest& poi : vPoi)
   {
      const CRACKEDSECTIONDETAILS* pCSD = GetCrackedSectionDetails(poi, bPositiveMoment);
      details.push_back(pCSD);
   }

   return details;
}

std::vector<Float64> pgsMomentCapacityEngineer::GetGirderTendonInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const
{
   std::vector<Float64> ept_initial_girder;

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IGirderTendonGeometry, pGirderTendonGeometry);
   DuctIndexType nGirderDucts = pGirderTendonGeometry->GetDuctCount(segmentKey);

   if (0 < nGirderDucts)
   {
      GET_IFACE(IPointOfInterest, pPoi);
      bool bIsOnGirder = pPoi->IsOnGirder(poi);

      GET_IFACE(IMaterials, pMaterial);
      const auto* pTendon = pMaterial->GetGirderTendonMaterial(segmentKey);
      Float64 EptGirder = pTendon->GetE();

      GET_IFACE(IPosttensionForce, pPTForce);
      for (DuctIndexType ductIdx = 0; ductIdx < nGirderDucts; ductIdx++)
      {
         Float64 fpe = 0;
         Float64 e = 0;
         if (bIsOnGirder)
         {
            fpe = pPTForce->GetGirderTendonStress(poi, intervalIdx, pgsTypes::End, ductIdx);
            if (fpe < 0)
            {
               fpe = 0;
            }
            e = fpe / EptGirder;
         }
         ept_initial_girder.push_back(e);
      }
   }

   return ept_initial_girder;
}

std::vector<Float64> pgsMomentCapacityEngineer::GetSegmentTendonInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const
{
   std::vector<Float64> ept_initial_segment;

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GET_IFACE(ISegmentTendonGeometry, pSegmentTendonGeometry);
   DuctIndexType nSegmentDucts = pSegmentTendonGeometry->GetDuctCount(segmentKey);
   if (0 < nSegmentDucts)
   {
      GET_IFACE(IPointOfInterest, pPoi);
      bool bIsOnSegment = pPoi->IsOnSegment(poi);

      GET_IFACE(IMaterials, pMaterial);
      const auto* pTendon = pMaterial->GetSegmentTendonMaterial(segmentKey);
      Float64 EptSegment = pTendon->GetE();

      GET_IFACE(IPosttensionForce, pPTForce);
      for (DuctIndexType ductIdx = 0; ductIdx < nSegmentDucts; ductIdx++)
      {
         Float64 fpe = 0;
         Float64 e = 0;
         if (bIsOnSegment)
         {
            fpe = pPTForce->GetSegmentTendonStress(poi, intervalIdx, pgsTypes::End, ductIdx);
            if (fpe < 0)
            {
               fpe = 0;
            }
            e = fpe / EptSegment;
         }
         ept_initial_segment.push_back(e);
      }
   }

   return ept_initial_segment;
}

std::vector<Float64> pgsMomentCapacityEngineer::GetStrandInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig) const
{
   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IMaterials, pMaterial);
   const auto* pStrand = pMaterial->GetStrandMaterial(segmentKey, pgsTypes::Straight); // we just want E so it's ok to use Straight

   GET_IFACE(IPointOfInterest, pPoi);
   CClosureKey closureKey;
   bool bIsInClosure = pPoi->IsInClosureJoint(poi, &closureKey);
   bool bIsOnSegment = pPoi->IsOnSegment(poi);
   bool bIsOnGirder = pPoi->IsOnGirder(poi);
   bool bIsInBoundaryPierDiaphragm = pPoi->IsInBoundaryPierDiaphragm(poi);

   GET_IFACE(ISegmentTendonGeometry, pSegmentTendonGeometry);
   DuctIndexType nSegmentDucts = pSegmentTendonGeometry->GetDuctCount(segmentKey);

   GET_IFACE(IGirderTendonGeometry, pGirderTendonGeometry);
   DuctIndexType nGirderDucts = pGirderTendonGeometry->GetDuctCount(segmentKey);

   GET_IFACE(ILibrary, pLib);
   GET_IFACE(ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& moment_capacity_criteria = pSpecEntry->GetMomentCapacityCriteria();
   bool bIncludeStrandsWithNegativeMoment = moment_capacity_criteria.bIncludeStrandForNegMoment;

   Float64 Eps = pStrand->GetE();
   std::vector<Float64> eps_initial; // initial strain in the prestressing strands (strain at effective prestress)
   if (bPositiveMoment || bIncludeStrandsWithNegativeMoment || 0 < nSegmentDucts || 0 < nGirderDucts)
   {
      // only consider strands in positive moment analysis or if there are ducts
      // otherwise, strands are ignored for negative moment analysis
      if (bIsOnSegment || bIsInBoundaryPierDiaphragm || bIsInClosure)
      {
         GET_IFACE(IStrandGeometry, pStrandGeometry);
         GET_IFACE(IPretensionForce, pPrestressForce);

         // effective prestress does not include reduction for prestress transfer (this is what we want so we can do per-strand reductions)
         Float64 fpe = pPrestressForce->GetEffectivePrestress(poi, strandType, intervalIdx, pgsTypes::End, pConfig);

         StrandIndexType nStrands = pStrandGeometry->GetStrandCount(segmentKey, strandType, pConfig);
         for (StrandIndexType strandIdx = 0; strandIdx < nStrands; strandIdx++)
         {
            Float64 transfer_length_factor = pPrestressForce->GetTransferLengthAdjustment(poi, strandType, pgsTypes::TransferLengthType::Maximum, strandIdx, pConfig);
            eps_initial.push_back(transfer_length_factor * fpe / Eps);
         }
      }
   }

   return eps_initial;
}

std::shared_ptr<const WBFL::Geometry::Plane3d> pgsMomentCapacityEngineer::GetGirderInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   const auto& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IPointOfInterest, pPoi);
   bool bIsOnSegment = pPoi->IsOnSegment(poi);
   if (!bIsOnSegment)
      return nullptr;

   // only UHPC accounts for initial strains in the concrete
   GET_IFACE(IMaterials, pMaterials);
   if (pMaterials->GetSegmentConcreteType(segmentKey) != pgsTypes::UHPC)
      return nullptr;

   ATLASSERT(pConfig == nullptr); // pConfig != nullptr when for design and we aren't supporting UHPC design just yet.
   // When we get to supporting UHPC design, I think we need to get Service I without PS and then get Prestress Stress 
   // separately using the pConfig. Also need to get Ec using pConfig

   // Want dead load stresses only (no live load).
   // Get stresses at the interval just before live load, but not after intervalIdx
   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();
   IntervalIndexType iIdx = Min(intervalIdx, liveLoadIntervalIdx - 1);

   // For positive moment, we want compression top, tension bottom (min top, max bottom)
   // For negative moment, we want tension top, compression bottom (max top, min bottom)
   GET_IFACE(IProductForces, pProdForces);
   auto batTop = pProdForces->GetBridgeAnalysisType(bPositiveMoment ? pgsTypes::Minimize : pgsTypes::Maximize);
   auto batBottom = pProdForces->GetBridgeAnalysisType(bPositiveMoment ? pgsTypes::Maximize: pgsTypes::Minimize);

   GET_IFACE(ILimitStateForces, pForces);
   Float64 fMinTop, fMaxTop;
   pForces->GetStress(iIdx, pgsTypes::ServiceI, poi, batTop, true/*include prestress*/, pgsTypes::TopGirder, &fMinTop, &fMaxTop);

   Float64 fMinBot, fMaxBot;
   pForces->GetStress(iIdx, pgsTypes::ServiceI, poi, batBottom, true/*include prestress*/, pgsTypes::BottomGirder, &fMinBot, &fMaxBot);

   Float64 fTop = (bPositiveMoment ? fMinTop : fMaxTop);
   Float64 fBot = (bPositiveMoment ? fMaxBot : fMinBot);

   // Stresses above already include stresses due to deck shrinkage
   //Float64 deltaf_tSS2, deltaf_bSS2;
   //pProdForces->GetDeckShrinkageStresses(poi, pgsTypes::TopGirder, pgsTypes::BottomGirder, &deltaf_tSS2, &deltaf_bSS2);

   //fTop += deltaf_tSS2;
   //fBot += deltaf_bSS2;

   Float64 Ec = pMaterials->GetSegmentEc(segmentKey, iIdx);

   GET_IFACE(ISectionProperties, pSectProps);
   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);
   Float64 Hg = pSectProps->GetHg(releaseIntervalIdx, poi);

   return CreateStrainPlane(0.0, fTop / Ec, -Hg, fBot / Ec);
}

std::shared_ptr<const WBFL::Geometry::Plane3d> pgsMomentCapacityEngineer::GetDeckInitialStrain(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Dslab,Float64 Dhaunch, bool bPositiveMoment) const
{
   const auto& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IPointOfInterest, pPoi);
   bool bIsOnSegment = pPoi->IsOnSegment(poi);
   if (!bIsOnSegment)
      return nullptr;

   // only UHPC accounts for initial strains in the concrete
   // Yes, this is correct - we want to check the segment concrete because the deck is never UHPC
   GET_IFACE(IMaterials, pMaterials);
   if (pMaterials->GetSegmentConcreteType(segmentKey) != pgsTypes::UHPC)
      return nullptr;

   // Want dead load stresses only (no live load).
   // Get stresses at the interval just before live load, but not after intervalIdx
   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();
   IntervalIndexType iIdx = Min(intervalIdx, liveLoadIntervalIdx - 1);

   GET_IFACE(IProductForces, pProdForces);
   auto [deltaf_dtSS2, deltaf_dbSS2] = pProdForces->GetDeckShrinkageStresses(poi, pgsTypes::TopDeck, pgsTypes::BottomDeck);

   Float64 deltaf_tLDF = 0;
   Float64 deltaf_bLDF = 0;

   Float64 f1 = deltaf_tLDF + deltaf_dtSS2;
   Float64 f2 = deltaf_bLDF + deltaf_dbSS2;

   auto castingRegionIdx = pPoi->GetDeckCastingRegion(poi);
   Float64 Ecd = pMaterials->GetDeckEc(castingRegionIdx, iIdx);

   return CreateStrainPlane(Dslab + Dhaunch, f1 / Ecd, 0.0, f2 / Ecd);
}


MOMENTCAPACITYDETAILS pgsMomentCapacityEngineer::ComputeMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   MOMENTCAPACITYDETAILS mcd;

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   pgsBondTool bondTool(m_pBroker, poi, pConfig);

   GET_IFACE(ISegmentTendonGeometry, pSegmentTendonGeometry);
   DuctIndexType nSegmentDucts = pSegmentTendonGeometry->GetDuctCount(segmentKey);

   GET_IFACE(IGirderTendonGeometry, pGirderTendonGeometry);
   DuctIndexType nGirderDucts = pGirderTendonGeometry->GetDuctCount(segmentKey);

   StrandIndexType Ns = 0;
   StrandIndexType Nh = 0;
   if (bPositiveMoment || 0 < nSegmentDucts || 0 < nGirderDucts)
   {
      // Strands only modeled for positive moment calculations or all calculations when ducts are present
      GET_IFACE(IStrandGeometry, pStrandGeom);
      Ns = pStrandGeom->GetStrandCount(segmentKey, pgsTypes::Straight, pConfig);
      Nh = pStrandGeom->GetStrandCount(segmentKey, pgsTypes::Harped, pConfig);
   }

   DuctIndexType NptSegment = 0;
   for (DuctIndexType ductIdx = 0; ductIdx < nSegmentDucts; ductIdx++)
   {
      NptSegment += pSegmentTendonGeometry->GetTendonStrandCount(segmentKey, ductIdx);
   }

   DuctIndexType NptGirder = 0;
   for (DuctIndexType ductIdx = 0; ductIdx < nGirderDucts; ductIdx++)
   {
      NptGirder += pGirderTendonGeometry->GetTendonStrandCount(segmentKey, ductIdx);
   }

   bool bIsSplicedGirder = (0 < (nSegmentDucts + nGirderDucts) ? true : false);

   // create a problem to solve
   CapacityProblem problem = BuildCapacityProblem(intervalIdx, poi, pConfig, bondTool, bPositiveMoment);
   const auto& section = problem.Section;

   mcd.Section = section;
   mcd.girderShapeIndex = problem.GirderShapeIndex;
   mcd.deckShapeIndex = problem.DeckShapeIndex;

   GET_IFACE(IMaterials, pMaterial);
   pgsTypes::ConcreteType concreteType = pMaterial->GetSegmentConcreteType(segmentKey);
   GET_IFACE(IPointOfInterest, pPoi);
   if (pPoi->IsInBoundaryPierDiaphragm(poi))
   {
      // if the POI is in a boundary pier diaphragm, the concrete is assumed to be
      // the same type as the deck.
      concreteType = pMaterial->GetDeckConcreteType();
   }

   std::shared_ptr<const MomentCapacitySolution> solution;
   if (section)
   {
      GET_IFACE(ILibrary, pLib);
      GET_IFACE(ISpecification, pSpec);
      const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
      const auto& moment_capacity_criteria = pSpecEntry->GetMomentCapacityCriteria();
      IndexType nSlices = moment_capacity_criteria.nMomentCapacitySlices;

      MomentCapacitySolver solver;
      solver.SetSection(section);
      solver.SetSlices(nSlices);
      solver.SetMaxIterations(50);

      // UHPC has tension capacity so we don't want the slices to grow over the tension zone so use a growth factor of 1.0
      // otherwise, we can make the tension slices larger over the depth of the section to speed up processing of slices that don't matter
      solver.SetSliceGrowthFactor(concreteType == pgsTypes::UHPC ? 1 : 3);

      // Set the convergence tolerance to 0.1N. This is more than accurate enough for the
      // output display. Output accuracy for SI = 0.01kN = 10N, for US = 0.01kip = 45N
      solver.SetTolerance(0.1);

      // determine neutral axis angle
      // compression is on the left side of the neutral axis
      Float64 na_angle = (bPositiveMoment ? 0.00 : M_PI);

      // Solves for the capacity with the strain increment e. There isn't a solution (nullptr) if equilibrium can't be found.
      using SolutionMethod = MomentCapacitySolver::SolutionMethod;
      struct FailedSolution
      {
         LPCTSTR Stage; // what was being solved
         std::_tstring Error; // why there isn't a solution
         IndexType Slices;
         Float64 e;
         Float64 Y;
         SolutionMethod Method;
      };
      std::vector<FailedSolution> vFailures;
      auto solve = [&solver, &vFailures, na_angle](LPCTSTR stage, Float64 e, Float64 Y, SolutionMethod method) -> std::shared_ptr<const MomentCapacitySolution>
      {
         try
         {
            return solver.Solve(0.0, na_angle, e, Y, method);
         }
         catch (const WBFL::RCSection::XRCSection& ex)
         {
            vFailures.push_back({ stage, ex.GetErrorMessage(), solver.GetSlices(), e, Y, method });
            return nullptr;
         }
      };

      // Gets the change in strain, from the initial condition, at a point in a shape when the total strain is "strain"
      auto strain_increment = [&section](IndexType shapeIdx, Float64 strain, const WBFL::Geometry::Point2d& pnt)
      {
         return strain - section->GetInitialStrain(shapeIdx)->GetZ(pnt.X(), pnt.Y());
      };

      auto startTime = std::chrono::steady_clock::now();

      if (pPoi->IsOnSegment(poi) && concreteType == pgsTypes::UHPC)
      {
         // use a minimum of 50 slices for UHPC. There is an abrupt change in the UHPC tension
         // model that doesn't get directly identified by the moment capacity solver. The moment capacity
         // solver identifies where the neutral axis is located and subdivides any slices that cross over the neutral axis.
         // For UHPC, the tension stress-strain model drops to zero at the localization strain. Ideally, the moment
         // capacity solver would identify this point and subdivide any slices that cross over that point, but it
         // doesn't. In order to have the drop off of tension capacity of the UHPC occur at the correct location,
         // smaller slices are needed. If the slices are large, then the UHPC may get too much credit for its tension
         // contribution to the overall section capacity.
         solver.SetSlices(Max(nSlices, (IndexType)50));

         IndexType gdrIndex = problem.GirderShapeIndex;
         IndexType deckIndex = problem.DeckShapeIndex;
         IndexType extremeTensionLayerIndex = problem.ExtremeTensionLayerIndex;

         // Compute capacity for the case of crushing of the deck concrete
         // This case only applies to positive moments
         // There isn't a deck if deckIndex is INVALID_INDEX
         if (bPositiveMoment && deckIndex != INVALID_INDEX)
         {
            // the strain must increase by this amount to get the strain at the top of the deck equal to the strain limit
            Float64 e = strain_increment(deckIndex, problem.CompressionStrainLimit, WBFL::Geometry::Point2d(0, section->GetShape(deckIndex).GetBoundingBox().Top()));
            mcd.ConcreteCrushingSolution = solve(_T("deck crushing"), e, 0.0, SolutionMethod::FixedCompressionStrain);
         }

         // Compute capacity for crushing of UHPC
         Float64 ecr = section->GetForegroundMaterial(gdrIndex)->GetStrainLimits().first;
         auto bbGirder = section->GetShape(gdrIndex).GetBoundingBox();

         // the strain must change by this amount at the face (top or bottom) of the girder to get the girder concrete to the crushing strain
         Float64 Y = (bPositiveMoment ? bbGirder.Top() : bbGirder.Bottom());
         Float64 e = strain_increment(gdrIndex, ecr, WBFL::Geometry::Point2d(0, Y));
         mcd.UHPCGirderCrushingSolution = solve(_T("UHPC girder crushing"), e, Y, SolutionMethod::FixedStrain);

         // Compute capacity at UHPC crack localization
         // the strain must increase by this amount to get to localization strain at the tension face of the girder
         Y = (bPositiveMoment ? bbGirder.Bottom() : bbGirder.Top());
         Float64 etloc = pMaterial->GetSegmentConcreteCrackLocalizationStrain(segmentKey);
         Float64 gamma_u = pMaterial->GetSegmentConcreteFiberOrientationReductionFactor(segmentKey);
         e = strain_increment(gdrIndex, gamma_u * etloc, WBFL::Geometry::Point2d(0, Y));
         mcd.UHPCCrackLocalizationSolution = solve(_T("UHPC crack localization"), e, Y, SolutionMethod::FixedStrain);

         // Solver for the case of reinforcement fracture
         // extremeTensionLayerIndex is INVALID_INDEX if there isn't any reinforcement in the section
         if (extremeTensionLayerIndex != INVALID_INDEX)
         {
            auto cg = section->GetShape(extremeTensionLayerIndex).GetProperties().GetCentroid();
            auto material = section->GetForegroundMaterial(extremeTensionLayerIndex);

            // the strain must increase by this amount to get to rupture from the initial conditions
            Float64 esr = material->GetStrainLimits().second; // this is the rupture strain
            e = strain_increment(extremeTensionLayerIndex, esr, cg);
            mcd.ReinforcementFractureSolution = solve(_T("reinforcement fracture"), e, cg.Y(), SolutionMethod::FixedStrain);

            // If there is reinforcement, we need to compute capacity at the reinforcement limit state
            // to determine the capacity reduction factor.
            // Compute capacity at the reinforcement limit state
            // assume straight strands are lowest in the cross section
            Float64 esl;
            auto strand = std::dynamic_pointer_cast<const WBFL::Materials::PSPowerFormulaModel>(material);
            if (bPositiveMoment && strand)
            {
               // for positive moment, use reinforcement limit for strands
               pgsTypes::StrandType strandType = pgsTypes::Straight;
               GET_IFACE(IStrandStressLimit, pAllow);
               Float64 fsl = pAllow->GetStrandStressLimitAfterLosses(segmentKey, strandType);
               
               // Need to determine the strain associated with this level of stress
               // using the stress-strain model. For grade 270 strand, fsl = 0.8fy = 194.4 ksi
               // and Eps = 28500 ksi, so fsl/Eps = 0.006821. If you plug this into the
               // power formula, you get 191.1 ksi. For this reason, we use a root finder
               // to get the exact strain for fsl.
               // if the stress-strain model is reduced do to lack of development length, we need to
               // reduce fsl as well.
               fsl *= strand->GetScalingFactor();
               // solve for the strain.
               WBFL::Math::BrentsRootFinder rootFinder;
               esl = rootFinder.FindRootInRange([&strand, fsl](Float64 strain) {return fsl - strand->ComputeStress(strain).first; }, 0.0, esr, 1.0e-8);
            }
            else if (bPositiveMoment)
            {
               // the extreme layer of tension reinforcement is girder rebar
               esl = 0.8 * material->GetYieldStrain(); // 0.8fy/Es, GS 1.5.2 (last bullet in list)
            }
            else
            {
               // for negative moment, assume reinforcement limit for deck rebar
               Float64 fy, fu, Es;
               if (deckIndex == INVALID_INDEX)
               {
                  // no deck, use segment rebar
                  pMaterial->GetSegmentLongitudinalRebarProperties(segmentKey,&Es, &fy, &fu);
               }
               else
               {
                  pMaterial->GetDeckRebarProperties(&Es, &fy, &fu);
               }
               Float64 fsl = 0.8 * fy; // GS 1.5.2 (last bullet in list)
               esl = fsl / Es;// this is the strain at the limit state
            }
            // the strain must increase by this amount to get to the limit state strain from the initial conditions
            e = strain_increment(extremeTensionLayerIndex, esl, cg);
            mcd.ReinforcementStressLimitStateSolution = solve(_T("reinforcement stress limit state"), e, cg.Y(), SolutionMethod::FixedStrain);
         }

         DetermineControllingSolution(bPositiveMoment, mcd);
         solution = mcd.GetControllingSolution();
      }
      else
      {
         mcd.Controlling = MOMENTCAPACITYDETAILS::ControllingType::ConcreteCrushing;
         mcd.ConcreteCrushingSolution = solve(_T("concrete crushing"), problem.CompressionStrainLimit, 0.0, SolutionMethod::FixedCompressionStrain);
         if (mcd.ConcreteCrushingSolution == nullptr)
         {
            // if the solution doesn't converge, try using more slices
            solver.SetSlices(2 * nSlices);
            mcd.ConcreteCrushingSolution = solve(_T("concrete crushing, twice the slices"), problem.CompressionStrainLimit, 0.0, SolutionMethod::FixedCompressionStrain);
         }
         solution = mcd.ConcreteCrushingSolution;

         if (solution && solution->GetGeneralSectionSolution()->ExceededStrainLimits())
         {
            // strain limit of reinforcement was exceeded
            WBFL_LOG(_T("PGS.MomentCapacity"), Trace, _T("Exceeded material strain limit"));

            if (moment_capacity_criteria.bConsiderReinforcementStrainLimit)
            {
               // based on the project criteria, we need to re-evaluate using the strain limit of the reinforcement
               // the shape that exceeds its limit by the most, controls
               IndexType shapeIdx = FindMostOverstrainedShape(*solution->GetGeneralSectionSolution());
               ATLASSERT(shapeIdx != INVALID_INDEX); // if this is INVALID_INDEX, we didn't find an over-strained slice but should have

               // the strain must increase by this amount from the initial condition to get to the fracture strain
               auto cg = section->GetShape(shapeIdx).GetProperties().GetCentroid();
               Float64 emax = section->GetForegroundMaterial(shapeIdx)->GetStrainLimits().second; // this is the fracture strain
               Float64 e = strain_increment(shapeIdx, emax, cg);
               mcd.ReinforcementFractureSolution = solve(_T("reinforcement fracture"), e, cg.Y(), SolutionMethod::FixedStrain);
               solution = mcd.ReinforcementFractureSolution;
               mcd.Controlling = MOMENTCAPACITYDETAILS::ControllingType::ReinforcementFracture;
            }
            mcd.bDevelopmentLengthReducedStress = problem.bDevelopmentLengthReducedStress;
         }

         if (solution == nullptr)
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            GET_IFACE(IEAFDisplayUnits, pDisplayUnits);

            CString msg;
            msg.Format(_T("An error occurred while computing %s moment capacity for %s at %s from the left end of the girder.\n(%s)\n(Location ID = %d).\nPlease send your file to technical support."),
               (bPositiveMoment ? _T("positive") : _T("negative")),
               SEGMENT_LABEL(segmentKey),
               FormatDimension(poi.GetDistFromStart(), pDisplayUnits->GetSpanLengthUnit()),
               vFailures.empty() ? _T("") : vFailures.back().Error.c_str(),
               poi.GetID()
            );
            pStatusCenter->Add(std::make_shared<pgsInformationalStatusItem>(m_StatusGroupID, m_scidMomentCapacity, msg));
         }
      }

      if (solution == nullptr || !vFailures.empty())
      {
         GET_IFACE(IEAFDisplayUnits, pDisplayUnits);
         const auto description = DescribeAnalysis(poi, bPositiveMoment, intervalIdx, pDisplayUnits.get()) + (pConfig ? _T(", trial design") : _T(""));

         std::_tstring reasons;
         for (const auto& failure : vFailures)
         {
            reasons += std::format(_T("\nNo solution for {}: {}"), failure.Stage, failure.Error);
         }

         if (solution && pPoi->IsOnSegment(poi) && concreteType == pgsTypes::UHPC)
         {
            // This is normal. Some of the UHPC conditions can't occur, for example the reinforcement doesn't fracture if the concrete crushes first
            WBFL_LOG(_T("PGS.MomentCapacity"), Debug, _T("Some conditions can't occur: {}{}"), description, reasons);
         }
         else if (solution)
         {
            WBFL_LOG(_T("PGS.MomentCapacity"), Warning, _T("The first moment capacity analysis failed, a second one with more slices worked and is used: {}{}"), description, reasons);
         }
         else
         {
            WBFL_LOG(_T("PGS.MomentCapacity"), Error, _T("The moment capacity analysis failed, the capacity is taken as zero: {}{}"), description, vFailures.empty() ? std::_tstring(_T("\nA strain limit is exceeded in every solution")) : reasons);
            if (!vFailures.empty())
            {
               static PGS::SolverFailureLog failureLog(MaxFailureDetails);
               const auto& failure = vFailures.back();
               failureLog.LogDetails(_T("PGS.MomentCapacity"), std::format(_T("{}, {}"), failure.Stage, description), [&]
               {
                  solver.SetSlices(failure.Slices);
                  solver.Solve(0.0, na_angle, failure.e, failure.Y, failure.Method);
               });
            }
         }
      }

      WBFL_LOG(_T("PGS.MomentCapacity"), Trace, _T("Duration = {:.3f} seconds"), std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count());
   }

   // gather up some useful information for the controlling solution
   Float64 Fz(0.0), Mx(0.0), My(0.0), C(0.0), T(0.0);
   if (solution)
   {
      Fz = solution->GetFz();
      Mx = solution->GetMx();
      My = solution->GetMy();
      C = solution->GetCompressionResultant();
      T = solution->GetTensionResultant();
   }

   ATLASSERT(IsZero(C + T, 0.5)); // equilibrium within 0.5 Newtons
   ATLASSERT(IsZero(Fz, 0.1));
   ATLASSERT(Mx != 0.0 ? IsZero(My / Mx, 0.30) : true);  // when there is an odd number of harped strands, the strands aren't always symmetrical
   // this will cause a small amount of off axis bending.
   // Only assert if the ratio of My/Mx is larger that the tolerance for zero
   // RAB: 6/2017 - loosened the tolerance because the deck bulb tees are non-symmetric girders even thought we are assuming unixaial bending. 

   Float64 Mn = -Mx; // opposite sign per documentation of moment capacity solver
   Mn = IsZero(Mn) ? 0.0 : Mn;
   mcd.Mn = Mn;
   mcd.C = C;
   mcd.T = T;

   // post process solution to get
   // depth to neutral axis, c
   // depth to compression resultant, dc
   // distance between compression and tension resultants, MomentArm
   // depth to extreme reinforcement, de
   // depth to extreme reinforcement for shear calc, de_shear
   // after stress at ultimate in the strands and tendons
   Float64 fps_avg = 0;
   Float64 fpt_avg_segment = 0;
   Float64 fpt_avg_girder = 0;

   if (IsZero(Mn) || solution == nullptr)
   {
      // dimensions have no meaning if no moment capacity
      mcd.c = 0.0;
      mcd.dc = 0.0;
      mcd.MomentArm = 0.0;
      mcd.de = 0.0;
      mcd.de_shear = 0.0;

      fps_avg = 0.0;
      fpt_avg_segment = 0.0;
      fpt_avg_girder = 0.0;
   }
   else
   {
      mcd.MomentArm = solution->GetMomentArm();
      mcd.c = solution->GetDepthToNeutralAxis();
      mcd.dc = solution->GetDepthToCompressionResultant();
      mcd.de = solution->GetDepthToTensionResultant();

#if defined _DEBUG
      ATLASSERT(IsEqual(mcd.MomentArm, fabs(Mn / T)));
      ATLASSERT(IsEqual(mcd.dc + mcd.MomentArm, mcd.de));

      // check depth to neutral axis
      // c is < 0 because it is on the left side of the line because compression is on the left side of the neutral axis
      Float64 _c2 = -WBFL::Geometry::GeometricOperations::ShortestOffsetToPoint(solution->GetNeutralAxis(), problem.CompressionPoint);
      ATLASSERT(IsEqual(mcd.c, _c2));
#endif

      // calculate average resultant stress in strands and tendons at ultimate
      // also determine de (see PCI BDM 8.4.1.2).
      // de = resultant of tension force due to reinforcement on the tension half of the beam
      Float64 H = problem.Height;
      Float64 Haunch = problem.HaunchDepth;
      Float64 H_over_2 = H / 2;
      GET_IFACE(IBridge, pBridge);
      Float64 tSlab = pBridge->GetStructuralSlabDepth(poi);
      Float64 t = 0; // sum of the tension forces 
      Float64 tde = 0; // sum of tension force * depth to reinforcement
      Float64 Aps = 0;
      Float64 Apt_Segment = 0;
      Float64 Apt_Girder = 0;
      enum class ReinforcementType { Strand, SegmentTendon, GirderTendon, GirderRebar, TopMatDeckRebar, BottomMatDeckRebar };
      const auto* pGeneralSolution = solution->GetGeneralSectionSolution();
      IndexType nSlices = pGeneralSolution->GetSliceCount();
      for (IndexType sliceIdx = 0; sliceIdx < nSlices; sliceIdx++)
      {
         const auto* pSlice = pGeneralSolution->GetSlice(sliceIdx);

         ReinforcementType reinforcementType;
         const auto& strName = section->GetName(pSlice->GetShapeIndex());
         if (strName.find(_T("Strand")) != std::_tstring::npos)
         {
            reinforcementType = ReinforcementType::Strand;
         }
         else if (strName.starts_with(_T("Segment Tendon")))
         {
            reinforcementType = ReinforcementType::SegmentTendon;
         }
         else if (strName.starts_with(_T("Girder Tendon")))
         {
            reinforcementType = ReinforcementType::GirderTendon;
         }
         else if (strName == _T("Girder Rebar"))
         {
            reinforcementType = ReinforcementType::GirderRebar;
         }
         else if (strName == _T("Top Mat Deck Rebar"))
         {
            reinforcementType = ReinforcementType::TopMatDeckRebar;
         }
         else if (strName == _T("Bottom Mat Deck Rebar"))
         {
            reinforcementType = ReinforcementType::BottomMatDeckRebar;
         }
         else
         {
            continue;
         }

         Float64 slice_area = pSlice->GetArea();
         Float64 cgY = pSlice->GetCentroid().Y();

         // We are computing the location of the resultant stress in the reinforcement.
         // The foreground stress times are slice_area is the force in the reinforcement.
         // Subtracting the background stress would be the net stress at the location and 
         // that's not what we need for this calculation.
         Float64 F = slice_area * pSlice->GetForegroundStress();
         Float64 d = (Haunch + tSlab) - cgY; // cgY is in girder section coordinates (Y=0 at top of non-composite girder)
         // subtracting from (Haunch+tSlab) makes d a distance from the top of composite girder section

         if (0 < F &&  // tension
            (
               (bPositiveMoment && ::IsGE(H_over_2, d)) || // on bottom half
               (!bPositiveMoment && ::IsLE(d, H_over_2))    // on top half
               )
            )
         {
            t += F;
            tde += F * d;
         }

         if (reinforcementType == ReinforcementType::Strand)
         {
            Aps += slice_area;
            fps_avg += F;
         }
         else if (reinforcementType == ReinforcementType::SegmentTendon)
         {
            Apt_Segment += slice_area;
            fpt_avg_segment += F;
         }
         else if (reinforcementType == ReinforcementType::GirderTendon)
         {
            Apt_Girder += slice_area;
            fpt_avg_girder += F;
         }
      } // next slice

      if (0 < Aps)
      {
         fps_avg /= Aps;
      }

      if (0 < Apt_Segment)
      {
         fpt_avg_segment /= Apt_Segment;
      }

      if (0 < Apt_Girder)
      {
         fpt_avg_girder /= Apt_Girder;
      }

      mcd.de_shear = (IsZero(t) ? 0 : tde / t);

      mcd.pnt_de.Move(0.0, (Haunch + tSlab) - mcd.de_shear);

      if (!bPositiveMoment)
      {
         // de_shear is measured from the top of the girder.
         // For negative moment, we want it to be measured from the bottom
         mcd.de_shear = H - mcd.de_shear;
      }

      if (IsZero(mcd.de_shear))
      {
         // de_shear is zero when there isn't any reinforcement on the "flexural tension side" of the member defined by
         // the mid-depth of the member. This typically occurs in spliced girders at intermediate piers where the
         // tendons are at the top of the girder and extended reinforcement is not modeled at the bottom of the girder
         // to make the positive moment connection. When de_shear is zero, analysis results are nonsense.
         // We will use the depth to the resultant tension force as de_shear
         mcd.de_shear = mcd.de;
      }
   }

   mcd.fps_avg = fps_avg;
   mcd.fpt_avg_segment = fpt_avg_segment;
   mcd.fpt_avg_girder = fpt_avg_girder;
   mcd.dt = problem.DepthToExtremeTensionLayer;

   WBFL_LOG(_T("PGS.MomentCapacity"), Trace, _T("X = {} ft   Mn = {} kip-ft My/Mx = {} fps_avg = {} KSI"),
      WBFL::Units::ConvertFromSysUnits(poi.GetDistFromStart(), WBFL::Units::Measure::Feet), WBFL::Units::ConvertFromSysUnits(Mn, WBFL::Units::Measure::KipFeet),
      My / Mn, WBFL::Units::ConvertFromSysUnits(fps_avg, WBFL::Units::Measure::KSI));

   // Calculation capacity reduction factor
   GET_IFACE(ISpecification, pSpec);
   mcd.Method = pSpec->GetMomentCapacityMethod();

   GET_IFACE(ILibrary, pLib);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());

   if (WBFL::LRFD::BDSManager::GetEdition() <= WBFL::LRFD::BDSManager::Edition::FifthEdition2010)
   {
      GET_IFACE_NOCHECK(ILongRebarGeometry, pLongRebarGeom);

      mcd.PPR = (bPositiveMoment ? pLongRebarGeom->GetPPRBottomHalf(poi, pConfig) : 0.0);
   }
   else
   {
      // PPR was removed from LRFD in 6th Edition, 2012. Use 1.0 for positive moments so
      // Phi = PhiRC + (PhiPS-PhiRC)*PPR = PhiRC + PhiPS - PhiRC = PhiPS and use 0.0 for negative moment so
      // Phi = PhiRC + (PhiPS-PhiRC)*0.0 = PhiRC
      //
      // See computation of Phi
      if (bIsSplicedGirder)
      {
         mcd.PPR = 1.0;
      }
      else
      {
         mcd.PPR = (bPositiveMoment ? 1.0 : 0.0);
      }
   }

   // net tensile strain in extreme layer of reinforcement
   // NOTE: net tensile strain isn't used for UHPC so it doesn't matter if the 0.003 strain isn't correct. The strain for UHPC is 0.0035
   // For positive moment the concrete in compression could be the deck or girder, for negative moment it is the girder.
   // We could use GetStrainLimits from material model to the compression strain limit. The minimum strain is going to be negative, 
   // so negate the value or change the equation to (mcd.c - mcd.dt).
   // For now, this calculation is fine.
   mcd.et = (mcd.dt - mcd.c) * 0.003 / (mcd.c);

   CClosureKey closureKey;
   if (pPoi->IsInClosureJoint(poi, &closureKey))
   {
      GET_IFACE(IResistanceFactors, pResistanceFactors);
      mcd.Phi = pResistanceFactors->GetClosureJointFlexureResistanceFactor(concreteType);
   }
   else if (pPoi->IsOnSegment(poi) && concreteType == pgsTypes::UHPC)
   {
      // Calculation phi for UHPC here. See GS Eq 1.5.4.2-1
      // The SpecLibraryEntry has tension controlled and compression controlled phi factors for UHPC
      // but we aren't using them right now. So, Phi for UHPC is basically hard coded here.
      // The SpecLibrary does not have any UI for the UHPC phi factors.
      if (mcd.ReinforcementStressLimitStateSolution)
      {
         ATLASSERT(problem.ExtremeTensionLayerIndex != INVALID_INDEX);
         Float64 Ysl = mcd.ReinforcementStressLimitStateSolution->GetCurvature();
         Float64 Yn = solution ? solution->GetCurvature() : 0.0;

         Float64 u = Yn / Ysl; // curvature ductility ratio
         GET_IFACE(IResistanceFactors, pResistanceFactors);
         Float64 ul = pResistanceFactors->GetDuctilityCurvatureRatioLimit();
         Float64 phi = 0.75 + 0.15 * (u - 1.0) / (ul - 1.0);
         phi = std::clamp(phi, 0.75, 0.90);
         mcd.Phi = phi;
      }
      else
      {
         // GS 1.6.3 - The strain compatibility approach defined in 1.6.3 shall be used for UHPC sections with bonded reinforcement.
         // If mcd.ReinforcementStressLimitStateSolution is null, there isn't any reinforcement so take phi to be zero
         ATLASSERT(problem.ExtremeTensionLayerIndex == INVALID_INDEX);
         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         GET_IFACE(IEAFDisplayUnits, pDisplayUnits);
         CString msg;
         msg.Format(_T("Bonded tension flexural reinforcement is not provided at %s from the left end of the girder (Location ID = %d). GS 1.6.3 requires the UHPC section to have bonded reinforcement. Capacity reduction factor set to 0.0"),
            FormatDimension(poi.GetDistFromStart(), pDisplayUnits->GetSpanLengthUnit()),poi.GetID());
         pStatusCenter->Add(std::make_shared<pgsInformationalStatusItem>(m_StatusGroupID, m_scidMomentCapacity, msg));

         mcd.Phi = 0.0;
      }
   }
   else
   {
      GET_IFACE(IResistanceFactors, pResistanceFactors);
      Float64 PhiRC, PhiPS, PhiSP, PhiC;
      pResistanceFactors->GetFlexureResistanceFactors(concreteType, &PhiPS, &PhiRC, &PhiSP, &PhiC);
      if (mcd.Method == LRFD_METHOD && pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::ThirdEditionWith2006Interims)
      {
         if (bIsSplicedGirder)
         {
            mcd.Phi = PhiSP;
         }
         else
         {
            mcd.Phi = PhiRC + (PhiPS - PhiRC) * mcd.PPR; // generalized form of 5.5.4.2.1-3
            // Removed in AASHTO LRFD 6th Edition 2012, however
            // PPR has been computed above to take this into account
         }
      }
      else
      {
         // WSDOT method 2005... LRFD 2006 and later

         // the method of compute phi based on strains was introduced in WSDOT 2005/LRFD 2006, however it only included
         // prestressing strand and grade 60 rebar. PGSuper can model grade 40-80 rebar. Use the strain based method
         // for computing Phi. This method is in WSDOT BDM 2012 and will be in LRFD 2013
         Float64 ecl, etl;
         if (bIsSplicedGirder)
         {
            // girder tendons are the primary reinforcement so use the girder tendon properties to get the flexure strain limit
            if (NptGirder == 0)
            {
               // no girder tendon... then use segment tendon
               const auto* pSegmentTendon = pMaterial->GetSegmentTendonMaterial(segmentKey);
               pResistanceFactors->GetFlexuralStrainLimits(pSegmentTendon->GetGrade(), pSegmentTendon->GetType(), &ecl, &etl);
            }
            else
            {
               const auto* pGirderTendon = pMaterial->GetGirderTendonMaterial(segmentKey);
               pResistanceFactors->GetFlexuralStrainLimits(pGirderTendon->GetGrade(), pGirderTendon->GetType(), &ecl, &etl);
            }
         }
         else
         {
            if (bPositiveMoment)
            {
               // we just want grade and type so using Straight is fine
               const auto* pStrand = pMaterial->GetStrandMaterial(segmentKey, pgsTypes::Straight);
               pResistanceFactors->GetFlexuralStrainLimits(pStrand->GetGrade(), pStrand->GetType(), &ecl, &etl);
            }
            else
            {
               WBFL::Materials::Rebar::Type rebarType;
               WBFL::Materials::Rebar::Grade deckRebarGrade;
               pMaterial->GetDeckRebarMaterial(&rebarType, &deckRebarGrade);
               pResistanceFactors->GetFlexuralStrainLimits(deckRebarGrade, &ecl, &etl);
            }
         }
         mcd.ecl = ecl;
         mcd.etl = etl;

         // Compute Phi based on the net tensile strain....
         if (IsZero(mcd.c))
         {
            if (bIsSplicedGirder)
            {
               mcd.Phi = PhiSP;
            }
            else
            {
               mcd.Phi = (bPositiveMoment ? PhiPS : PhiRC); // there is no moment capacity, use PhiRC for phi instead of dividing by zero
            }
         }
         else
         {
            if (bIsSplicedGirder)
            {
               mcd.Phi = PhiC + (PhiSP - PhiC) * (mcd.et - ecl) / (etl - ecl);
            }
            else
            {
               if (bPositiveMoment && (0 < Ns + Nh + NptSegment + NptGirder))
               {
                  // Prestressed case
                  mcd.Phi = PhiC + (PhiPS - PhiC) * (mcd.et - ecl) / (etl - ecl);
               }
               else
               {
                  // Plain reinforced case
                  mcd.Phi = PhiC + (PhiRC - PhiC) * (mcd.et - ecl) / (etl - ecl);
               }
            }
         }

         if (bIsSplicedGirder)
         {
            mcd.Phi = std::clamp(mcd.Phi, Min(PhiC, PhiSP), Max(PhiC, PhiSP));
         }
         else
         {
            Float64 PhiMax = PhiRC + (PhiPS - PhiRC) * mcd.PPR;
            mcd.Phi = std::clamp(mcd.Phi, Min(PhiC, PhiMax), Max(PhiC, PhiMax));
         }
      }
   }
   mcd.Mr = mcd.Phi * mcd.Mn;

   // deal with over reinforced sections, if applicable
   mcd.bOverReinforced = false;
   if (mcd.Method == LRFD_METHOD && pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::ThirdEditionWith2006Interims)
   {
      mcd.bOverReinforced = (0.42 < (mcd.c / mcd.de)) ? true : false;
      if (mcd.bOverReinforced)
      {
         GET_IFACE(IMaterials, pMaterial);
         Float64 de = mcd.de;
         Float64 c = mcd.c;

         Float64 hf;
         Float64 b;
         Float64 bw;
         Float64 fc;
         Float64 Beta1;
         if (bPositiveMoment)
         {
            GET_IFACE(ISectionProperties, pProps);
            GET_IFACE(IBridge, pBridge);
            GET_IFACE(IGirder, pGdr);

            bw = pGdr->GetWebWidth(poi);

            if (IsNonstructuralDeck(pBridge->GetDeckType()))
            {
               b = pGdr->GetTopFlangeWidth(poi);
               hf = pGdr->GetMinTopFlangeThickness(poi);
               fc = pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx);
               Beta1 = WBFL::LRFD::ConcreteUtil::Beta1(fc);
            }
            else
            {
               b = pProps->GetEffectiveFlangeWidth(poi);
               hf = pBridge->GetStructuralSlabDepth(poi);
               fc = pMaterial->GetDeckDesignFc(intervalIdx);
               Beta1 = WBFL::LRFD::ConcreteUtil::Beta1(fc);
            }
         }
         else
         {
            GET_IFACE(IGirder, pGdr);
            hf = pGdr->GetMinBottomFlangeThickness(poi);
            b = pGdr->GetBottomWidth(poi);
            bw = pGdr->GetWebWidth(poi);
            fc = pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx);
            Beta1 = WBFL::LRFD::ConcreteUtil::Beta1(fc);
         }

         mcd.FcSlab = fc;
         mcd.b = b;
         mcd.bw = bw;
         mcd.hf = hf;
         mcd.Beta1Slab = Beta1;

         if (c <= hf)
         {
            mcd.bRectSection = true;
            mcd.MnMin = (0.36 * Beta1 - 0.08 * Beta1 * Beta1) * fc * b * de * de;
         }
         else
         {
            // T-section behavior
            mcd.bRectSection = false;
            mcd.MnMin = (0.36 * Beta1 - 0.08 * Beta1 * Beta1) * fc * bw * de * de
               + 0.85 * Beta1 * fc * (b - bw) * hf * (de - 0.5 * hf);
         }

         if (!bPositiveMoment)
         {
            mcd.MnMin *= -1;
         }
      }
      else
      {
         // Dummy values
         mcd.bRectSection = true;
         mcd.MnMin = 0;
      }
   }

#if defined _DEBUG
   pgsMomentCapacityEngineer* pThis = const_cast<pgsMomentCapacityEngineer*>(this);
   pThis->m_Log << _T("Dist from end ") << poi.GetDistFromStart() << WBFL::Debug::endl;
   pThis->m_Log << _T("-------------------------") << WBFL::Debug::endl << WBFL::Debug::endl;
#endif

   return mcd;
}

void pgsMomentCapacityEngineer::ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,MINMOMENTCAPDETAILS* pmmcd) const
{
   const MOMENTCAPACITYDETAILS* pmcd = GetMomentCapacityDetails(intervalIdx,poi,bPositiveMoment);

   const CRACKINGMOMENTDETAILS* pcmd = GetCrackingMomentDetails(intervalIdx,poi,bPositiveMoment);

   ComputeMinMomentCapacity(intervalIdx,poi,bPositiveMoment,pmcd,pcmd,pmmcd);
}

void pgsMomentCapacityEngineer::ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,MINMOMENTCAPDETAILS* pmmcd) const
{
   const MOMENTCAPACITYDETAILS* pmcd = GetMomentCapacityDetails(intervalIdx,poi,bPositiveMoment,&config);

   CRACKINGMOMENTDETAILS cmd;
   GetCrackingMomentDetails(intervalIdx, poi, config, bPositiveMoment, &cmd);

   ComputeMinMomentCapacity(intervalIdx,poi,bPositiveMoment,pmcd,&cmd,pmmcd);
}

void pgsMomentCapacityEngineer::ComputeMinMomentCapacity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const MOMENTCAPACITYDETAILS* pmcd,const CRACKINGMOMENTDETAILS* pcmd,MINMOMENTCAPDETAILS* pmmcd) const
{
   Float64 Mr;     // Nominal resistance (phi*Mn)
   Float64 MrMin;  // Minimum nominal resistance - Min(MrMin1,MrMin2)
   Float64 MrMin1; // 1.2Mcr
   Float64 MrMin2; // 1.33Mu
   Float64 Mu_StrengthI;
   Float64 Mu_StrengthII;
   Float64 Mu;     // Limit State Moment
   Float64 Mcr;    // Cracking moment

   GET_IFACE(ILimitStateForces,pLimitStateForces);
   bool bPermit = pLimitStateForces->IsStrengthIIApplicable( poi.GetSegmentKey() );

   GET_IFACE(ILibrary,pLib);
   GET_IFACE(ISpecification,pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   bool bAfter2002  = ( pSpecEntry->GetSpecificationCriteria().GetEdition() >= WBFL::LRFD::BDSManager::Edition::SecondEditionWith2003Interims ? true : false );
   bool bBefore2012 = ( pSpecEntry->GetSpecificationCriteria().GetEdition() <  WBFL::LRFD::BDSManager::Edition::SixthEdition2012 ? true : false );

   GET_IFACE(IProductForces,pProdForces);
   pgsTypes::BridgeAnalysisType bat = pProdForces->GetBridgeAnalysisType(bPositiveMoment ? pgsTypes::Maximize : pgsTypes::Minimize);

   Mr = pmcd->Phi * pmcd->Mn;

   if ( bAfter2002 && bBefore2012 )
   {
      Mcr = (bPositiveMoment ? Max(pcmd->Mcr,pcmd->McrLimit) : Min(pcmd->Mcr,pcmd->McrLimit));
   }
   else
   {
      Mcr = pcmd->Mcr;
   }
   Mcr = IsZero(Mcr) ? 0 : Mcr;


   if ( bPositiveMoment )
   {
      Float64 MuMin_StrengthI, MuMax_StrengthI;
      pLimitStateForces->GetMoment(intervalIdx,pgsTypes::StrengthI,poi,bat,&MuMin_StrengthI,&MuMax_StrengthI);
      Mu_StrengthI = MuMax_StrengthI;
   }
   else
   {
      Mu_StrengthI = pLimitStateForces->GetSlabDesignMoment(pgsTypes::StrengthI,poi,bat);
   }
      
   if ( bPermit )
   {
      if ( bPositiveMoment )
      {
         Float64 MuMin_StrengthII, MuMax_StrengthII;
         pLimitStateForces->GetMoment(intervalIdx,pgsTypes::StrengthII,poi,bat,&MuMin_StrengthII,&MuMax_StrengthII);
         Mu_StrengthII = MuMax_StrengthII;
      }
      else
      {
         Mu_StrengthII = pLimitStateForces->GetSlabDesignMoment(pgsTypes::StrengthII,poi,bat);
      }
   }
   else
   {
      Mu_StrengthII = (bPositiveMoment ? DBL_MAX : -DBL_MAX);
   }

   pgsTypes::LimitState ls; // limit state of controlling Mu (greatest magnitude)
   if ( bPermit )
   {
      if ( fabs(Mu_StrengthII) < fabs(Mu_StrengthI) )
      {
         Mu = Mu_StrengthI;
         ls = pgsTypes::StrengthI;
      }
      else
      {
         Mu = Mu_StrengthII;
         ls = pgsTypes::StrengthII;
      }
   }
   else
   {
      Mu = Mu_StrengthI;
      ls = pgsTypes::StrengthI;
   }
   Mu = IsZero(Mu) ? 0 : Mu;

   if ( WBFL::LRFD::BDSManager::Edition::SixthEdition2012 <= pSpecEntry->GetSpecificationCriteria().GetEdition() )
   {
      MrMin1 = Mcr;
   }
   else
   {
      MrMin1 = 1.20*Mcr;
   }


   MrMin2 = 1.33*Mu;
   MrMin =  (bPositiveMoment ? Min(MrMin1,MrMin2) : Max(MrMin1,MrMin2));

   if (ls==pgsTypes::StrengthI)
   {
      pmmcd->LimitState = _T("Strength I");
   }
   else 
   {
      ATLASSERT(ls==pgsTypes::StrengthII);
      pmmcd->LimitState = _T("Strength II");
   }

   pmmcd->Mr     = Mr;
   pmmcd->MrMin  = MrMin;
   pmmcd->MrMin1 = MrMin1;
   pmmcd->MrMin2 = MrMin2;
   pmmcd->Mu     = Mu;
   pmmcd->Mcr    = Mcr;
}

void pgsMomentCapacityEngineer::ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const
{
   Float64 fcpe = 0; // compressive stress in concrete due to effective prestress forces only
                     // (after allowance for all prestress losses) at extreme fiber of 
                     // section where tensile stress is caused by externally applied loads

   GET_IFACE(IBridge, pBridge);
   pgsTypes::SupportedDeckType deckType = pBridge->GetDeckType();
   pgsTypes::StressLocation stressLocation = (bPositiveMoment ? pgsTypes::BottomGirder : (IsStructuralDeck(deckType) ? pgsTypes::TopDeck : pgsTypes::TopGirder));

   // Compute stress due to prestressing
   Float64 dfcpe = GetPretensionStressForFcpe(intervalIdx, poi, stressLocation, nullptr);
   if ( dfcpe < 0 )
   {
      fcpe += dfcpe; // only want compression stress
   }

   // Compute stress due to tendons
   GET_IFACE(IProductForces,pProductForces);
   pgsTypes::BridgeAnalysisType bat = pProductForces->GetBridgeAnalysisType(bPositiveMoment ? pgsTypes::Maximize : pgsTypes::Minimize);
   Float64 fDummy;
   pProductForces->GetStress(intervalIdx,pgsTypes::pftPostTensioning,poi,bat,rtCumulative,stressLocation,stressLocation,&dfcpe,&fDummy);
   if ( dfcpe < 0 )
   {
      fcpe += dfcpe;
   }

   // We have computed a compression stress so its sign is < 0. However, in the context of computing
   // the cracking moment, we want the equal and opposite tension stress that must overcome this compression
   // to induce cracking. Change sign of stress for use in LRFD Eq. 5.6.3.3-1 (pre2017: 5.7.3.3.2-1)
   ATLASSERT(fcpe <= 0);
   fcpe *= -1;

   ComputeCrackingMoment(intervalIdx,poi,fcpe,bPositiveMoment,pcmd);
}

void pgsMomentCapacityEngineer::ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const
{
   Float64 fcpe; // Stress at bottom of non-composite girder due to prestress

#if defined _DEBUG
   // version of this method with GDRCONFIG does not apply to spliced girder bridges
   GET_IFACE(IGirderTendonGeometry,pTendonGeom);
   ATLASSERT(pTendonGeom->GetDuctCount(poi.GetSegmentKey()) == 0);
#endif

   if ( bPositiveMoment )
   {
      // Get stress at bottom of girder due to prestressing
      // Using negative because we want the amount tensile stress required to overcome the
      // precompression. Only compression is wanted.
      // This is the same prestress stress as the version of this method without GDRCONFIG, so design and
      // specification checking get the same cracking moment for the same configuration.
      fcpe = -Min(0.0, GetPretensionStressForFcpe(intervalIdx, poi, pgsTypes::BottomGirder, &config));
   }
   else
   {
      // no precompression in the slab
      fcpe = 0;
   }

   ComputeCrackingMoment(intervalIdx,config,poi,fcpe,bPositiveMoment,pcmd);
}

Float64 pgsMomentCapacityEngineer::GetPretensionStressForFcpe(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation stressLocation, const GDRCONFIG* pConfig) const
{
   // Returns the stress at stressLocation due to the effective pretension force only (compression < 0).
   // fcpe is the compressive stress due to effective prestress forces only, after allowance for all
   // prestress losses (LRFD 5.6.3.3).
   GET_IFACE(ILossParameters, pLossParams);
   if (pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP)
   {
      // The time-step pretension stress does not include the time-dependent losses (they are separate product forces)
      // so apply the effective prestress force to the section at release
      CHECK(pConfig == nullptr); // design is not supported with time-step analysis
      GET_IFACE(IPretensionForce, pPrestressForce);
      GET_IFACE(IStrandGeometry, pStrandGeom);
      GET_IFACE(IPretensionStresses, pPrestress);
      GET_IFACE(IIntervals, pIntervals);
      Float64 Pps = pPrestressForce->GetPrestressForce(poi, pgsTypes::Permanent, intervalIdx, pgsTypes::End, pgsTypes::TransferLengthType::Maximum);
      IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(poi.GetSegmentKey());
      auto eps = pStrandGeom->GetEccentricity(releaseIntervalIdx, poi, pgsTypes::Permanent); // eccentricity of non-composite section. The precompression acts on the girder alone, so biaxial effects are included
      return pPrestress->GetStress(releaseIntervalIdx, poi, stressLocation, Pps, eps);
   }
   else
   {
      // Use the same prestress stress as the stress checks. It is consistent with the section properties mode:
      // with transformed properties, the force before transfer is applied to the transformed section, which implicitly
      // accounts for elastic shortening and elastic gains, so the force must not be reduced for them as well.
      // The precompression is applied to the girder alone at release, so its biaxial effects are included (changes after erection are uniaxial).
      // The live load elastic gain is excluded because it is caused by an externally applied load, not by the prestress.
      // Maximum transfer length is used for a lower bound on the prestress near the ends.
      GET_IFACE(IPretensionStresses, pPrestress);
      return pPrestress->GetStress(intervalIdx, poi, stressLocation, false/*no live load*/, pgsTypes::ServiceI, INVALID_INDEX, pgsTypes::TransferLengthType::Maximum, pConfig);
   }
}

void pgsMomentCapacityEngineer::GetCrackingMomentFactors(bool bPositiveMoment,Float64* pG1,Float64* pG2,Float64* pG3) const
{
   if ( WBFL::LRFD::BDSManager::Edition::SixthEdition2012 <= WBFL::LRFD::BDSManager::GetEdition() )
   {
      *pG1 = 1.6; // all other concrete structures (not-segmental)
      *pG2 = 1.1; // bonded strand/tendon

      if ( bPositiveMoment )
      {
         *pG3 = 1.0; // prestressed concrete
      }
      else
      {
         GET_IFACE(IBridge,pBridge);
         if ( IsNonstructuralDeck(pBridge->GetDeckType()) )
         {
            *pG3 = 1.0; // prestress concrete (no deck, so all we have is the beam)
         }
         else
         {
            GET_IFACE(IMaterials,pMaterials);
            Float64 E,fy,fu;
            pMaterials->GetDeckRebarProperties(&E,&fy,&fu);

            *pG3 = fy/fu;
         }
      }
   }
   else
   {
      *pG1 = 1.0;
      *pG2 = 1.0;
      *pG3 = 1.0;
   }
}

void pgsMomentCapacityEngineer::ComputeCrackingMoment(IntervalIndexType intervalIdx,const GDRCONFIG& config,const pgsPointOfInterest& poi,Float64 fcpe,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const
{
   Float64 Mdnc; // Dead load moment on non-composite girder
   Float64 fr;   // Rupture stress
   Float64 Sb;   // Bottom section modulus of non-composite girder
   Float64 Sbc;  // Bottom section modulus of composite girder

   // Get dead load moment on non-composite girder
   Mdnc = GetNonCompositeDeadLoadMoment(intervalIdx,poi,bPositiveMoment,&config);
   fr = GetModulusOfRupture(intervalIdx,poi,bPositiveMoment,&config);

   GetSectionProperties(intervalIdx,poi,config,bPositiveMoment,&Sb,&Sbc);

   Float64 g1,g2,g3;
   GetCrackingMomentFactors(bPositiveMoment,&g1,&g2,&g3);

   ComputeCrackingMoment(g1,g2,g3,fr,fcpe,Mdnc,Sb,Sbc,pcmd);
}

void pgsMomentCapacityEngineer::ComputeCrackingMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,Float64 fcpe,bool bPositiveMoment,CRACKINGMOMENTDETAILS* pcmd) const
{
   Float64 Mdnc; // Dead load moment on non-composite girder
   Float64 fr;   // Rupture stress
   Float64 Sb;   // Bottom section modulus of non-composite girder
   Float64 Sbc;  // Bottom section modulus of composite girder

   // Get dead load moment on non-composite girder
   Mdnc = GetNonCompositeDeadLoadMoment(intervalIdx,poi,bPositiveMoment);
   fr = GetModulusOfRupture(intervalIdx,poi,bPositiveMoment);

   GetSectionProperties(intervalIdx,poi,bPositiveMoment,&Sb,&Sbc);

   Float64 g1,g2,g3;
   GetCrackingMomentFactors(bPositiveMoment,&g1,&g2,&g3);

   ComputeCrackingMoment(g1,g2,g3,fr,fcpe,Mdnc,Sb,Sbc,pcmd);
}

Float64 pgsMomentCapacityEngineer::GetNonCompositeDeadLoadMoment(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const GDRCONFIG* pConfig) const
{
   GET_IFACE(IProductForces,pProductForces);

   pgsTypes::BridgeAnalysisType bat = pProductForces->GetBridgeAnalysisType(bPositiveMoment ? pgsTypes::Maximize : pgsTypes::Minimize);

   Float64 Mdnc = 0; // Dead load moment on non-composite girder

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   if ( bPositiveMoment )
   {
      GET_IFACE(IBridge,pBridge);
      GET_IFACE(IIntervals,pIntervals);
      IntervalIndexType intervalIdx;
      if ( IsStructuralDeck(pBridge->GetDeckType()) )
      {
         IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();
         intervalIdx = compositeIntervalIdx - 1;
      }
      else
      {
         intervalIdx = pIntervals->GetIntervalCount() - 1;
      }

      // Girder moment
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftGirder,poi, bat, rtCumulative);

      // Slab moment
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftSlab,   poi, bat, rtCumulative);
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftSlabPad,poi, bat, rtCumulative);

      // Diaphragm moment
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftDiaphragm,poi, bat, rtCumulative);

      // Shear Key moment
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftShearKey,poi, bat, rtCumulative);

      // User DC and User DW
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftUserDC,poi, bat, rtCumulative);
      Mdnc += pProductForces->GetMoment(intervalIdx,pgsTypes::pftUserDW,poi, bat, rtCumulative);
   }

   if (pConfig)
   {
      // add effect of different slab offset
      Float64 deltaSlab = pProductForces->GetDesignSlabMomentAdjustment(poi,pConfig);
      Mdnc += deltaSlab;

      Float64 deltaSlabPad = pProductForces->GetDesignSlabPadMomentAdjustment(poi,pConfig);
      Mdnc += deltaSlabPad;
   }

   Mdnc = IsZero(Mdnc) ? 0 : Mdnc;

   return Mdnc;
}

Float64 pgsMomentCapacityEngineer::GetModulusOfRupture(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,const GDRCONFIG* pConfig) const
{
   GET_IFACE(IMaterials,pMaterial);

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IPointOfInterest, pPoi);
   CClosureKey closureKey;
   bool bOnSegment = pPoi->IsOnSegment(poi);
   bool bInClosureJoint = pPoi->IsInClosureJoint(poi, &closureKey);
   bool bUHPC = (bOnSegment && IsUHPC(pMaterial->GetSegmentConcreteType(segmentKey)));
   
   GET_IFACE(IBridge, pBridge);
   bool bNonstructuralDeck = IsNonstructuralDeck(pBridge->GetDeckType());

   Float64 fr;   // Rupture stress

   if ((bPositiveMoment && bUHPC)  // Positive moment with UHPC segment or closure
      ||  // -OR-
      (!bPositiveMoment && bNonstructuralDeck && bUHPC) // Negative moment with nonstructural deck (moment is taken by girder) and UHPC segment or closure
      )
   {
      ATLASSERT(pConfig == nullptr); // Not designing for UHPC yet so pConfig should be nullptr
      if (pMaterial->GetSegmentConcreteType(segmentKey) == pgsTypes::PCI_UHPC)
      {
         // PCI UHPC uses the tensile stress limit at service limit state, ft, instead of modulus of rupture, fr
         GET_IFACE(IConcreteStressLimits, pLimits);
         fr = pLimits->GetConcreteTensionStressLimit(poi, pgsTypes::BottomGirder, StressCheckTask(intervalIdx, pgsTypes::ServiceIII, pgsTypes::Tension), true, true);
      }
      else
      {
         ATLASSERT(pMaterial->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC);
         fr = pMaterial->GetSegmentConcreteDesignEffectiveCrackingStrength(segmentKey);
      }
   }
   else if (bPositiveMoment)
   {
      if (pConfig)
      {
         fr = pMaterial->GetFlexureModRupture(pConfig->fc28, pConfig->ConcType);
      }
      else
      {
         if (bOnSegment)
         {
            fr = pMaterial->GetSegmentFlexureFr(segmentKey, intervalIdx);
         }
         else if (bInClosureJoint)
         {
            fr = pMaterial->GetClosureJointFlexureFr(closureKey, intervalIdx);
         }
         else
         {
            IndexType deckCastingRegionIdx = pPoi->GetDeckCastingRegion(poi);
            fr = pMaterial->GetDeckFlexureFr(deckCastingRegionIdx, intervalIdx);
         }
      }
   }
   else
   {
      // negative moment
      if (bNonstructuralDeck)
      {
         // deck is not structural so moment is carried by the girder
         // NOTE: currently we don't support non-structural and no-deck spliced girders. 
         //       When that happens, we need to deal with the POI being in a closure joint
         ATLASSERT(bInClosureJoint == false);
         if (pConfig)
         {
            ATLASSERT(!bUHPC); // not support design with UHPC yet
            fr = pMaterial->GetFlexureModRupture(pConfig->fc28, pConfig->ConcType);
         }
         else
         {
            if (pMaterial->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC)
            {
               // GS 1.6.3.3 - substitute ft,cr for fr
               fr = pMaterial->GetSegmentConcreteDesignEffectiveCrackingStrength(segmentKey);
            }
            else
            {
               fr = pMaterial->GetSegmentFlexureFr(segmentKey, intervalIdx);
            }
         }
      }
      else
      {
         GET_IFACE(IPointOfInterest, pPoi);
         IndexType deckCastingRegionIdx = pPoi->GetDeckCastingRegion(poi);
         fr = pMaterial->GetDeckFlexureFr(deckCastingRegionIdx,intervalIdx);
      }
   }

   return fr;
}

void pgsMomentCapacityEngineer::GetSectionProperties(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bPositiveMoment,Float64* pSb,Float64* pSbc) const
{
   GET_IFACE(ISectionProperties,pSectProp);

   Float64 Sb;   // Bottom section modulus of non-composite girder
   Float64 Sbc;  // Bottom section modulus of composite girder

   // Get the section moduli
   if ( bPositiveMoment )
   {
      GET_IFACE(IPointOfInterest,pPoi);

      Sbc = pSectProp->GetS(intervalIdx,poi,pgsTypes::BottomGirder);
      CClosureKey closureKey;
      if ( pPoi->IsInClosureJoint(poi,&closureKey) || pPoi->IsInBoundaryPierDiaphragm(poi) )
      {
         Sb = Sbc;
      }
      else
      {
         GET_IFACE(IIntervals,pIntervals);
         IntervalIndexType idx = pIntervals->GetLastNoncompositeInterval();
         Sb  = pSectProp->GetS(idx,poi,pgsTypes::BottomGirder);
      }
   }
   else
   {

      GET_IFACE(IBridge, pBridge);
      pgsTypes::SupportedDeckType deckType = pBridge->GetDeckType();
      pgsTypes::StressLocation stressLocation = (IsStructuralDeck(deckType) ? pgsTypes::TopDeck : pgsTypes::TopGirder);
      Sbc = pSectProp->GetS(intervalIdx,poi,stressLocation);
      Sb  = Sbc;
   }

   *pSb  = Sb;
   *pSbc = Sbc;
}

void pgsMomentCapacityEngineer::GetSectionProperties(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG& config,bool bPositiveMoment,Float64* pSb,Float64* pSbc) const
{
   GET_IFACE(ISectionProperties,pSectProp);

   Float64 Sb;   // Bottom section modulus of non-composite girder
   Float64 Sbc;  // Bottom section modulus of composite girder

   // 90 day strength isn't applicable to strength limit states (only stress limit states, LRFD 5.12.3.2.4)
   // so use 28day properties
   GET_IFACE(ILibrary, pLib);
   GET_IFACE(ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& limit_state_concrete_strength_criteria = pSpecEntry->GetLimitStateConcreteStrengthCriteria();

   // Trick code:
   // if bUse90DayConcreteStrength is true, we need to use fc28. However, GetS uses fc from the config object
   // config can't be changed because it is const. create a copy, change the copy if needed, then use
   // the copy in GetS
   GDRCONFIG my_config = config;
   if (limit_state_concrete_strength_criteria.bUse90DayConcreteStrength)
   {
      my_config.fc = my_config.fc28;
   }


   // Get the section moduli
   if ( bPositiveMoment )
   {
      GET_IFACE(IIntervals,pIntervals);
      IntervalIndexType idx = pIntervals->GetLastNoncompositeInterval();
      Sb = pSectProp->GetS(idx, poi, pgsTypes::BottomGirder, &my_config);
      Sbc = pSectProp->GetS(intervalIdx, poi, pgsTypes::BottomGirder, &my_config);
   }
   else
   {
      GET_IFACE(IBridge, pBridge);
      pgsTypes::SupportedDeckType deckType = pBridge->GetDeckType();
      pgsTypes::StressLocation stressLocation = (IsStructuralDeck(deckType) ? pgsTypes::TopDeck : pgsTypes::TopGirder);
      Sbc = pSectProp->GetS(intervalIdx, poi, stressLocation, &my_config);
      Sb  = Sbc;
   }

   *pSb  = Sb;
   *pSbc = Sbc;
}

void pgsMomentCapacityEngineer::ComputeCrackingMoment(Float64 g1,Float64 g2,Float64 g3,Float64 fr,Float64 fcpe,Float64 Mdnc,Float64 Sb,Float64 Sbc,CRACKINGMOMENTDETAILS* pcmd) const
{
   Float64 Mcr = (g1*fr + g2*fcpe)*Sbc + Mdnc; // NOTE this is the same as -Mdnc(Sbc/Sb - 1).   -Mdnc(-1) = +Mdnc
   if (!IsZero(Sb))
   {
      Mcr -= Mdnc*(Sbc / Sb);
   }

   Mcr *= g3;

   GET_IFACE(ILibrary,pLib);
   GET_IFACE(ISpecification,pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   bool bAfter2002 = ( pSpecEntry->GetSpecificationCriteria().GetEdition() >= WBFL::LRFD::BDSManager::Edition::SecondEditionWith2003Interims ? true : false );
   if ( bAfter2002 )
   {
      Float64 McrLimit = Sbc*fr;
      pcmd->McrLimit = McrLimit;
   }

   pcmd->Mcr  = Mcr;
   pcmd->Mdnc = Mdnc;
   pcmd->fr   = fr;
   pcmd->fcpe = fcpe;
   pcmd->Sb   = Sb;
   pcmd->Sbc  = Sbc;
   pcmd->g1   = g1;
   pcmd->g2   = g2;
   pcmd->g3   = g3;
}

void pgsMomentCapacityEngineer::AnalyzeCrackedSection(const pgsPointOfInterest& poi,bool bPositiveMoment,CRACKEDSECTIONDETAILS* pCSD) const
{
   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();
   const MOMENTCAPACITYDETAILS* pmcd = GetMomentCapacityDetails(liveLoadIntervalIdx, poi, bPositiveMoment);

   if (pmcd->Section == nullptr)
      return; // there isn't any concrete at this location, so there isn't a section to analyze

   // determine neutral axis angle
   // compression is on the left side of the neutral axis
   Float64 na_angle = (bPositiveMoment ? 0.00 : M_PI);

   WBFL::RCSection::CrackedSectionSolver solver;
   solver.SetSection(pmcd->Section);
   solver.SetSlices(1);
   solver.SetSliceGrowthFactor(2);
   solver.SetTolerance(0.001);
   try
   {
      pCSD->CrackedSectionSolution = solver.Solve(na_angle);
   }
   catch (WBFL::RCSection::XRCSection& ex)
   {
      // There isn't an answer to continue with. Whoever stops the request logs the exception, so tell it where this happened
      GET_IFACE(IEAFDisplayUnits, pDisplayUnits);
      const auto description = DescribeAnalysis(poi, bPositiveMoment, liveLoadIntervalIdx, pDisplayUnits.get());
      static PGS::SolverFailureLog failureLog(MaxFailureDetails);
      failureLog.LogDetails(_T("PGS.CrackedSection"), _T("cracked section, ") + description, [&] {solver.Solve(na_angle); });
      ex.AddContext(_T("location"), description);
      throw;
   }

   ///////////////////////////////////////////
   // Compute I-crack
   ///////////////////////////////////////////

   // transform properties into girder material
   GET_IFACE(IMaterials,pMaterials);
   Float64 Eg = pMaterials->GetSegmentEc(segmentKey,liveLoadIntervalIdx);
   auto shape_properties = pCSD->CrackedSectionSolution->GetElasticProperties().TransformProperties(Eg);

   pCSD->Icr = shape_properties.GetIxx(); // Icrack for girder
   pCSD->c = shape_properties.GetYtop(); // distance from top of section to the cracked centroid
}

std::shared_ptr<WBFL::Materials::PSPowerFormulaModel> CreatePowerFormulaModel(const WBFL::Materials::PsStrand* pStrand)
{
   using WBFL::Materials::PsStrand;
   using WBFL::Materials::StrandGrade;
   using WBFL::Materials::StrandType;

   StrandGrade grade = StrandGrade::Grade270;
   switch (pStrand->GetGrade())
   {
   case PsStrand::Grade::Gr1725: grade = StrandGrade::Grade250; break;
   case PsStrand::Grade::Gr1860: grade = StrandGrade::Grade270; break;
   case PsStrand::Grade::Gr2070: grade = StrandGrade::Grade300; break;
   default: ATLASSERT(false); // is there a new strand grade?
   }

   auto model = std::make_shared<WBFL::Materials::PSPowerFormulaModel>(_T("Strand"));
   model->SetStrandGrade(grade);
   model->SetStrandType(pStrand->GetType() == PsStrand::Type::LowRelaxation ? StrandType::LowRelaxation : StrandType::StressRelieved);
   return model;
}

std::pair<std::shared_ptr<const StressStrainModel>,bool> pgsMomentCapacityEngineer::CreateStrandMaterial(const CSegmentKey& segmentKey,const pgsBondTool& bondTool,pgsTypes::StrandType strandType,StrandIndexType strandIdx) const
{
   GET_IFACE(IPointOfInterest, pPoi);
   Float64 development_length_factor = 1.0;
   if(pPoi->IsOnSegment(bondTool.GetPOI())) development_length_factor = bondTool.GetDevelopmentLengthFactor(strandIdx, strandType);

   ATLASSERT(IsGE(0.0,development_length_factor)); // development length factor can be zero if the POI is at a location where the strand id debonded

   GET_IFACE(IMaterials, pMaterial);
   auto model = CreatePowerFormulaModel(pMaterial->GetStrandMaterial(segmentKey, strandType));

   bool bDevelopmentLengthReducedStress = (development_length_factor < 1); // capacity of strand is being reduced because of development length
   if (bDevelopmentLengthReducedStress)
   {
      // reduced stress per LRFD Fig C5.9.4.3.2-1, development_length_factor = fpx/fps -> fpx = (development_length_factor)*fps
      model->SetScalingFactor(development_length_factor);
   }

   return { model, bDevelopmentLengthReducedStress };
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateSegmentTendonMaterial(const CSegmentKey& segmentKey) const
{
   GET_IFACE(IMaterials,pMaterial);
   return CreatePowerFormulaModel(pMaterial->GetSegmentTendonMaterial(segmentKey));
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateGirderTendonMaterial(const CGirderKey& girderKey) const
{
   GET_IFACE(IMaterials, pMaterial);
   return CreatePowerFormulaModel(pMaterial->GetGirderTendonMaterial(girderKey));
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateGirderMaterial(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig) const
{
   GET_IFACE(ILibrary, pLib);
   GET_IFACE(ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& limit_state_concrete_strength_criteria = pSpecEntry->GetLimitStateConcreteStrengthCriteria();

   GET_IFACE(IPointOfInterest, pPoi);

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   CClosureKey closureKey;
   bool bIsInClosure = pPoi->IsInClosureJoint(poi, &closureKey);
   bool bIsOnSegment = pPoi->IsOnSegment(poi);
   bool bIsOnGirder = pPoi->IsOnGirder(poi);
   bool bIsInBoundaryPierDiaphragm = pPoi->IsInBoundaryPierDiaphragm(poi);

   GET_IFACE(IMaterials, pMaterial);
   auto concreteType = (bIsOnSegment ? pMaterial->GetSegmentConcreteType(segmentKey) : bIsInClosure ? pMaterial->GetClosureJointConcreteType(closureKey) : pgsTypes::Normal);

   if (!bIsInBoundaryPierDiaphragm && concreteType == pgsTypes::PCI_UHPC)
   {
      ASSERT(bIsOnSegment); // can't be in closure joint for UHPC
      auto matGirder = std::make_shared<WBFL::Materials::PCIUHPCModel>(_T("PCI-UHPC"));

      if (pConfig)
      {
         matGirder->SetFc(pConfig->fc28);
      }
      else
      {
         matGirder->SetFc(pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx));
      }
      return matGirder;
   }
   else if (!bIsInBoundaryPierDiaphragm && concreteType == pgsTypes::UHPC)
   {
      ASSERT(bIsOnSegment); // can't be in closure joint for UHPC
      auto matGirder = std::make_shared<WBFL::Materials::UHPCModel>(_T("UHPC"));

      if (pConfig)
      {
         matGirder->SetFc(pConfig->fc28);
      }
      else
      {
         matGirder->SetFc(pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx));
      }

      GET_IFACE(IConcreteStressLimits,pLimits);

      const auto& pConcrete = pMaterial->GetSegmentConcrete(segmentKey);
      const auto* pLRFDConcrete = dynamic_cast<const WBFL::LRFD::LRFDConcreteBase*>(pConcrete.get());

      Float64 k1, k2;
      pLRFDConcrete->GetEcCorrectionFactors(&k1, &k2);

      matGirder->SetCompressiveStrainLimit(pLRFDConcrete->GetCompressiveStrainLimit());
      matGirder->SetK1(k1*k2);
      matGirder->SetAlpha(pLRFDConcrete->GetCompressionResponseReductionFactor());
      matGirder->SetFtcr(pLRFDConcrete->GetDesignEffectiveCrackingStrength());
      matGirder->SetFtloc(pLRFDConcrete->GetCrackLocalizationStrength());
      matGirder->Set_etloc(pLRFDConcrete->GetCrackLocalizationStrain());
      matGirder->SetGamma(pLimits->GetUHPCTensionStressLimitCoefficient(segmentKey));


      return matGirder;
   }
   else
   {
      auto matGirder = std::make_shared<WBFL::Materials::UnconfinedConcreteModel>(_T("Concrete"));
      if (pConfig)
      {
         matGirder->SetFc(limit_state_concrete_strength_criteria.bUse90DayConcreteStrength ? pConfig->fc28 /*if 90 day strength option is enabled, force fc to the 28 day value*/ : pConfig->fc);
      }
      else
      {
         if (bIsInClosure)
         {
            // poi is in a closure joint
            if (limit_state_concrete_strength_criteria.bUse90DayConcreteStrength)
            {
               matGirder->SetFc(pMaterial->GetClosureJointFc28(closureKey));
            }
            else
            {
               matGirder->SetFc(pMaterial->GetClosureJointDesignFc(closureKey, intervalIdx));
            }
         }
         else if (bIsOnSegment)
         {
            if (limit_state_concrete_strength_criteria.bUse90DayConcreteStrength)
            {
               matGirder->SetFc(pMaterial->GetSegmentFc28(segmentKey));
            }
            else
            {
               matGirder->SetFc(pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx));
            }
         }
         else
         {
            ATLASSERT(bIsInBoundaryPierDiaphragm);
            // poi is not in the segment and isn't in a closure joint
            // this means the POI is in a cast-in-place diaphragm between girder groups
            // LRFD 5.12.3.3.10 (5.14.1.4.10) says if the diaphragm is confined by the girders, the girder strength can be used.
            if (IsDiaphragmConfined(poi))
            {
               if (limit_state_concrete_strength_criteria.bUse90DayConcreteStrength)
               {
                  matGirder->SetFc(pMaterial->GetSegmentFc28(segmentKey));
               }
               else
               {
                  matGirder->SetFc(pMaterial->GetSegmentDesignFc(segmentKey, intervalIdx));
               }
            }
            else
            {
               // assume deck concrete is used for the diaphragm.
               if (limit_state_concrete_strength_criteria.bUse90DayConcreteStrength)
               {
                  matGirder->SetFc(pMaterial->GetDeckFc28());
               }
               else
               {
                  matGirder->SetFc(pMaterial->GetDeckDesignFc(intervalIdx));
               }
            }
         }
      }
      return matGirder;
   }
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateGirderRebarMaterial(const pgsPointOfInterest& poi) const
{
   GET_IFACE(IMaterials,pMaterial);
   GET_IFACE(IPointOfInterest,pPoi);

   const CSegmentKey& segmentKey = poi.GetSegmentKey();
   CClosureKey closureKey;
   bool bIsInClosure   = pPoi->IsInClosureJoint(poi,&closureKey);
   bool bIsOnSegment   = pPoi->IsOnSegment(poi);

   Float64 E, Fy, Fu;
   if (bIsInClosure)
   {
      pMaterial->GetClosureJointLongitudinalRebarProperties(closureKey, &E, &Fy, &Fu);
   }
   else if (bIsOnSegment)
   {
      pMaterial->GetSegmentLongitudinalRebarProperties(segmentKey, &E, &Fy, &Fu);
   }
   else
   {
      ATLASSERT(pPoi->IsInBoundaryPierDiaphragm(poi));
      pMaterial->GetDeckRebarProperties(&E, &Fy, &Fu);
   }

   WBFL::Materials::Rebar::Type barType;
   WBFL::Materials::Rebar::Grade barGrade;
   pMaterial->GetSegmentLongitudinalRebarMaterial(segmentKey, &barType, &barGrade);
   return std::make_shared<WBFL::Materials::RebarModel>(_T("Rebar"), Fy, E, WBFL::Materials::Rebar::GetElongation(barType, barGrade, WBFL::Materials::Rebar::Size::bs3));
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateSlabMaterial(IntervalIndexType intervalIdx) const
{
   GET_IFACE(IMaterials, pMaterial);

   auto matSlab = std::make_shared<WBFL::Materials::UnconfinedConcreteModel>(_T("Concrete"));
   matSlab->SetFc(pMaterial->GetDeckDesignFc(intervalIdx));
   return matSlab;
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateSlabRebarMaterial() const
{
   GET_IFACE(IMaterials, pMaterial);

   Float64 E, Fy, Fu;
   pMaterial->GetDeckRebarProperties(&E, &Fy, &Fu);

   WBFL::Materials::Rebar::Type barType;
   WBFL::Materials::Rebar::Grade barGrade;
   pMaterial->GetDeckRebarMaterial(&barType, &barGrade);
   return std::make_shared<WBFL::Materials::RebarModel>(_T("Rebar"), Fy, E, WBFL::Materials::Rebar::GetElongation(barType, barGrade, WBFL::Materials::Rebar::Size::bs3));
}

std::shared_ptr<const StressStrainModel> pgsMomentCapacityEngineer::CreateLongitudinalJointMaterial(IntervalIndexType intervalIdx) const
{
   GET_IFACE(IMaterials, pMaterial);
   if (pMaterial->GetLongitudinalJointConcreteType() == pgsTypes::PCI_UHPC)
   {
      auto matLongitudinalJoints = std::make_shared<WBFL::Materials::PCIUHPCModel>(_T("PCI-UHPC"));
      matLongitudinalJoints->SetFc(pMaterial->GetLongitudinalJointFc(intervalIdx));
      return matLongitudinalJoints;
   }
   else if (pMaterial->GetLongitudinalJointConcreteType() == pgsTypes::UHPC)
   {
      auto matLongitudinalJoints = std::make_shared<WBFL::Materials::UHPCModel>(_T("UHPC"));
      matLongitudinalJoints->SetFc(pMaterial->GetLongitudinalJointFc(intervalIdx));
      return matLongitudinalJoints;
   }
   else
   {
      auto matLongitudinalJoints = std::make_shared<WBFL::Materials::UnconfinedConcreteModel>(_T("Concrete"));
      matLongitudinalJoints->SetFc(pMaterial->GetLongitudinalJointFc(intervalIdx));
      return matLongitudinalJoints;
   }
}

pgsMomentCapacityEngineer::CapacityProblem pgsMomentCapacityEngineer::BuildCapacityProblem(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG* pConfig,const pgsBondTool& bondTool,bool bPositiveMoment) const
{
   CapacityProblem problem;

   // beam shape
   GET_IFACE(IShapes, pShapes);
   CComPtr<IShape> shapeBeam;
   IndexType gdrIndex, deckIndex;
   pShapes->GetSegmentSectionShape(intervalIdx, poi, false, pgsTypes::scGirder, &shapeBeam, &gdrIndex, &deckIndex);
   if (shapeBeam == nullptr)
   {
      // if the poi is at a location where concrete doesn't exist in the current interval, there isn't a shape to be analyzed
      // this can happen at the centerline of a pier diaphragm before the pier diaphragm is cast
      // there is no moment capacity for this case
      return problem;
   }
   problem.GirderShapeIndex = gdrIndex;
   problem.DeckShapeIndex = deckIndex;

   GET_IFACE(IPointOfInterest,pPoi);

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   CClosureKey closureKey;
   bool bIsInClosure   = pPoi->IsInClosureJoint(poi,&closureKey);
   bool bIsOnSegment   = pPoi->IsOnSegment(poi);
   bool bIsOnGirder    = pPoi->IsOnGirder(poi);
   bool bIsInBoundaryPierDiaphragm = pPoi->IsInBoundaryPierDiaphragm(poi);

   GET_IFACE(ISegmentTendonGeometry, pSegmentTendonGeometry);
   DuctIndexType nSegmentDucts = pSegmentTendonGeometry->GetDuctCount(segmentKey);

   GET_IFACE(IGirderTendonGeometry, pGirderTendonGeometry);
   DuctIndexType nGirderDucts = pGirderTendonGeometry->GetDuctCount(segmentKey);

   GET_IFACE(IStrandGeometry, pStrandGeom);
   StrandIndexType Ns = pStrandGeom->GetStrandCount(segmentKey, pgsTypes::Straight,pConfig);
   StrandIndexType Nh = pStrandGeom->GetStrandCount(segmentKey, pgsTypes::Harped,pConfig);

   GET_IFACE(ILibrary, pLib);
   GET_IFACE(ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& moment_capacity_criteria = pSpecEntry->GetMomentCapacityCriteria();
   bool bIncludeRebar = moment_capacity_criteria.bIncludeRebar; // only include rebar if permitted by the project criteria... 
   bool bIncludeStrandsWithNegativeMoment = moment_capacity_criteria.bIncludeStrandForNegMoment;


   //
   // Build the section
   //
   auto section = std::make_shared<GeneralSection>();
   problem.Section = section;

   // girder concrete 
   // could be girder segment, closure joint, or intermediate pier diaphragm based on location of POI
   auto ssGirder = CreateGirderMaterial(intervalIdx, poi, pConfig);
   problem.CompressionStrainLimit = ssGirder->GetStrainLimits().first; // compression strain limit of girder concrete

   auto girder_initial_strain = GetGirderInitialStrain(intervalIdx, poi, bPositiveMoment, pConfig);

   ModelShape(*section, shapeBeam, ssGirder, girder_initial_strain, false);

   // so far there is no deck in the model.... 
   // if this is for positive moment the compression point is top center, otherwise bottom center
   auto locate = [](IXYPosition* pPosition, LocatorPointType lp)
   {
      CComPtr<IPoint2d> pnt;
      pPosition->get_LocatorPoint(lp, &pnt);
      return geomUtil::GetPoint(pnt);
   };
   CComQIPtr<IXYPosition> posBeam(shapeBeam);
   problem.CompressionPoint = locate(posBeam, bPositiveMoment ? lpTopCenter : lpBottomCenter);
   WBFL::Geometry::Point2d pntTension = locate(posBeam, bPositiveMoment ? lpBottomCenter : lpTopCenter); // location of the extreme tension face

   // Adds reinforcement to the section and keeps track of the layer that is furthest from the compression face
   Float64 dt = 0; // depth from compression face to extreme layer of tensile reinforcement
   Float64 Yc = problem.CompressionPoint.Y(); // elevation of the extreme compression fiber
   auto add_reinforcement = [&section, &problem, &dt, Yc](LPCTSTR strName, Float64 area, const WBFL::Geometry::Point2d& location, std::shared_ptr<const StressStrainModel> fgMaterial, std::shared_ptr<const StressStrainModel> bgMaterial, Float64 initialStrain)
   {
      section->AddShape(strName, std::make_shared<WBFL::Geometry::GenericShape>(area, location), fgMaterial, bgMaterial, std::make_shared<WBFL::Geometry::Plane3d>(initialStrain), 1.0/*unit elongation length*/);

      Float64 _dt = fabs(Yc - location.Y());
      if (dt < _dt)
      {
         dt = _dt;
         problem.ExtremeTensionLayerIndex = section->GetShapeCount() - 1;
      }
   };

   GET_IFACE(IBridge, pBridge);
   pgsTypes::SupportedDeckType deckType = pBridge->GetDeckType();

   // strand and rebar are measured from down from the top of the precast section
   // If we have a no-deck girder, we have to adjust the depth to the bar/strand
   // by the sacrificial depth
   Float64 sacDepth = 0;
   if (deckType == pgsTypes::sdtNone )
   {
      sacDepth = pBridge->GetSacrificalDepth();
   }

   if ( bPositiveMoment || bIncludeStrandsWithNegativeMoment || 0 < nSegmentDucts || 0 < nGirderDucts) // only model strands for positive moment, the spec says to use them, or if there are tendons in the model
   {
      // strands
      if ( bIsOnSegment || bIsInBoundaryPierDiaphragm || bIsInClosure)
      {
         std::array<std::vector<Float64>, 2> eps_initial;
         eps_initial[pgsTypes::Straight] = GetStrandInitialStrain(intervalIdx, poi, bPositiveMoment, pgsTypes::Straight, pConfig);
         eps_initial[pgsTypes::Harped] = GetStrandInitialStrain(intervalIdx, poi, bPositiveMoment, pgsTypes::Harped, pConfig);


         GET_IFACE(IBridgeDescription, pIBridgeDesc);
         const CPrecastSegmentData* pSegment = pIBridgeDesc->GetPrecastSegmentData(segmentKey);
         pgsTypes::AdjustableStrandType adj_type = pSegment->Strands.GetAdjustableStrandType();
         std::array<CString, 2> strStrandType{ _T("Straight"),pgsTypes::asHarped == adj_type ? _T("Harped") : _T("Adj. Straight") };

         GET_IFACE(IMaterials, pMaterial);

         GET_IFACE(IStrandGeometry, pStrandGeom);
         for ( int i = 0; i < 2; i++ ) // straight and harped strands
         {
            StrandIndexType nStrands = (i == 0 ? Ns : Nh);
            pgsTypes::StrandType strandType = (pgsTypes::StrandType)(i);
          
            const auto* pStrand = pMaterial->GetStrandMaterial(segmentKey, strandType);
            Float64 aps = pStrand->GetNominalArea();
            Float64 dps = pStrand->GetNominalDiameter();
         
            CComPtr<IPoint2dCollection> points; // strand points are in Girder Section Coordinates
            if ( pConfig )
            {
               pStrandGeom->GetStrandPositionsEx(poi, pConfig->PrestressConfig, strandType, &points);
            }
            else
            {
               pStrandGeom->GetStrandPositions(poi, strandType, &points);
            }

            for (StrandIndexType strandIdx = 0; strandIdx < nStrands; strandIdx++)
            {
               // if the strand has a very small transfer length factor, it's not bonded yet, don't consider it
               // if the strand does have a very small transfer length factor but is an extended strand, consider it
               //    because an extended strand, even though prestress force isn't transfered yet, the strand is anchored and contributes to capacity
               // if the transfer length is small (but non-zero) and the strand is debonded ignore it because the section capacity will be governed by debonding of these strands
               //    even though the capacity without these strands is greater - which is what we want
               bool bIsExtendedStrand = pStrandGeom->IsExtendedStrand(poi, strandIdx, strandType, pConfig);
               Float64 bond_start, bond_end;
               bool bIsDebonded = pStrandGeom->IsStrandDebonded(segmentKey, strandIdx, strandType, pConfig, &bond_start, &bond_end);
               Float64 transfer_length_factor = bondTool.GetTransferLengthFactor(strandIdx, strandType);
               if ((bIsDebonded && transfer_length_factor < 0.5) || (IsZero(transfer_length_factor) && !bIsExtendedStrand)) continue;

               // get one strand from the row and get it's Y value (all strands in the row are at the same elevation)
               CComPtr<IPoint2d> point;
               points->get_Item(strandIdx, &point);
               WBFL::Geometry::Point2d location = geomUtil::GetPoint(point);

               // this Y value is measured from the top of the precast section
               // if there isn't a deck and we are using a sacrificial wearing surface
               // we need to deducted the sacrificial depth
               location.Offset(0, sacDepth);

               // if the POI is off the segment and the strand is extended, it's not stressed, use a decompression strain of 0.0
               // otherwise use the provided value
               Float64 epsi = (!bIsOnSegment && bIsExtendedStrand) ? 0.0 : eps_initial[strandType][strandIdx];

               auto [ssStrand, bDevelopmentLengthReducedStress] = CreateStrandMaterial(segmentKey, bondTool, strandType, strandIdx);
               problem.bDevelopmentLengthReducedStress |= bDevelopmentLengthReducedStress;

               CString strName;
               strName.Format(_T("%s%s Strand %d"), bIsExtendedStrand ? _T("Extended ") : _T(""), strStrandType[strandType], LABEL_INDEX(strandIdx));
               add_reinforcement(strName, aps, location, ssStrand, ssGirder, epsi);
            } // next strand
         } // next strand type
      } // bIsOnSegment
   } // bPositiveMoment


     // Segment PT Tendons
   if (bIsOnSegment && 0 < nSegmentDucts)
   {
      auto ssSegmentTendon = CreateSegmentTendonMaterial(segmentKey);

      std::vector<Float64> ept_initial_segment = GetSegmentTendonInitialStrain(intervalIdx, poi);
      ASSERT(ept_initial_segment.size() == nSegmentDucts);
      for (DuctIndexType ductIdx = 0; ductIdx < nSegmentDucts; ductIdx++)
      {
         if (pSegmentTendonGeometry->IsOnDuct(poi))
         {
            CComPtr<IPoint2d> point;
            pSegmentTendonGeometry->GetSegmentDuctPoint(poi, ductIdx, &point);

            Float64 area = pSegmentTendonGeometry->GetSegmentTendonArea(segmentKey, intervalIdx, ductIdx);

            CString strName;
            strName.Format(_T("Segment Tendon %d"), LABEL_DUCT(ductIdx));
            add_reinforcement(strName, area, geomUtil::GetPoint(point), ssSegmentTendon, ssGirder, ept_initial_segment[ductIdx]);
         }
      }
   }

   // Girder PT Tendons
   if ( bIsOnGirder && 0 < nGirderDucts )
   {
      auto ssGirderTendon = CreateGirderTendonMaterial(segmentKey);

      std::vector<Float64> ept_initial_girder = GetGirderTendonInitialStrain(intervalIdx, poi);
      ATLASSERT(ept_initial_girder.size() == nGirderDucts);
      for ( DuctIndexType ductIdx = 0; ductIdx < nGirderDucts; ductIdx++ )
      {
         if (pGirderTendonGeometry->IsOnDuct(poi, ductIdx))
         {
            CComPtr<IPoint2d> point;
            pGirderTendonGeometry->GetGirderDuctPoint(poi, ductIdx, &point);

            Float64 area = pGirderTendonGeometry->GetGirderTendonArea(segmentKey, intervalIdx, ductIdx);

            CString strName;
            strName.Format(_T("Girder Tendon %d"), LABEL_DUCT(ductIdx));
            add_reinforcement(strName, area, geomUtil::GetPoint(point), ssGirderTendon, ssGirder, ept_initial_girder[ductIdx]);
         }
      }
   }

   // girder rebar
   if ( bIncludeRebar // only include rebar if permitted by the project criteria... 
        ||   // ... EXCEPT...
        (IsNonstructuralDeck(deckType) && !bPositiveMoment) // it must be included for negative moment capacity of "no deck" bridge systems (the girder has the only reinforcement available to develop capacity)
      )
   {
      GET_IFACE(ILongRebarGeometry, pRebarGeom);

      pgsPointOfInterest barCutPoi(poi);
      if ( (bIncludeRebar && !bIsOnSegment) // girder rebar is included, but the section is not on the girder
         || // OR
         (IsNonstructuralDeck(deckType) && !bPositiveMoment && !bIsOnSegment) // Negaive moment, nonstructural deck, and not on girder
         )
      {
      	 // We are including girder rebar and the POI is not on the segment
      	 // or we are doing negative moment capacity for a "no deck" bridge and the current POI is not on the segment.
         // In this case, use the POI at the face of the segment
         // The development length factor will be zero at the face of the segment, so the only bars
         // that will get modeled are extended bars, which is what we want
         if (poi.HasAttribute(POI_SPAN | POI_0L))
         {
            PoiList vPoi;
            pPoi->GetPointsOfInterest(poi.GetSegmentKey(), POI_START_FACE, &vPoi);
            ATLASSERT(vPoi.size() == 1);
            barCutPoi = vPoi.front();
            ATLASSERT(barCutPoi.HasAttribute(POI_START_FACE));
         }
         else if (poi.HasAttribute(POI_SPAN | POI_10L))
         {
            PoiList vPoi;
            pPoi->GetPointsOfInterest(poi.GetSegmentKey(), POI_END_FACE, &vPoi);
            ATLASSERT(vPoi.size() == 1);
            barCutPoi = vPoi.front();
            ATLASSERT(barCutPoi.HasAttribute(POI_END_FACE));
         }
      }

      auto ssGirderRebar = CreateGirderRebarMaterial(poi);

      CComPtr<IRebarSection> rebar_section;
      pRebarGeom->GetRebars(barCutPoi,&rebar_section);
      
      CComPtr<IEnumRebarSectionItem> enumItems;
      rebar_section->get__EnumRebarSectionItem(&enumItems);

      CComPtr<IRebarSectionItem> item;
      while ( enumItems->Next(1,&item,nullptr) != S_FALSE )
      {
         CComPtr<IPoint2d> location;
         item->get_Location(&location);

         CComPtr<IRebar> rebar;
         item->get_Rebar(&rebar);
         Float64 as;
         rebar->get_NominalArea(&as);

         Float64 dev_length_factor = pRebarGeom->GetDevLengthFactor(barCutPoi,item);

         if (dev_length_factor > 0) // don't add bars that are cut off
         {
            WBFL::Geometry::Point2d pntBar = geomUtil::GetPoint(location);
            pntBar.Offset(0, sacDepth);
            add_reinforcement(_T("Girder Rebar"), dev_length_factor * as, pntBar, ssGirderRebar, ssGirder, 0.0);
         }

         item.Release();
      }
   }

   // add the longitudinal joints to the model
   GET_IFACE(IBridgeDescription, pIBridgeDesc);
   if (pIBridgeDesc->GetBridgeDescription()->HasStructuralLongitudinalJoints())
   {
      auto ssLongitudinalJoints = CreateLongitudinalJointMaterial(intervalIdx);

      CComPtr<IShape> leftJointShape, rightJointShape;
      pShapes->GetJointShapes(intervalIdx, poi, false, pgsTypes::scGirder, &leftJointShape, &rightJointShape);

      if (leftJointShape)
      {
         AddConcreteShape(*section, _T("Left Long. Joint"), leftJointShape, ssLongitudinalJoints, nullptr, nullptr/*initial strain needed here*/);
      }

      if (rightJointShape)
      {
         AddConcreteShape(*section, _T("Right Long. Joint"), rightJointShape, ssLongitudinalJoints, nullptr, nullptr/*initial strain needed here*/);
      }

      if (leftJointShape || rightJointShape)
      {
         // longitudinal joint compressive strain limit governs over the girder's limit
         problem.CompressionStrainLimit = Max(problem.CompressionStrainLimit, ssLongitudinalJoints->GetStrainLimits().first);
      }
   }

   // add the deck to the model
   IndexType deckCastingRegionIdx = pPoi->GetDeckCastingRegion(poi);

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType compositeDeckIntervalIdx = pIntervals->GetCompositeDeckInterval(deckCastingRegionIdx);

   GET_IFACE(ISectionProperties, pSectProp);
   Float64 Weff = pSectProp->GetEffectiveFlangeWidth(poi);
   Float64 Dslab = pBridge->GetStructuralSlabDepth(poi);
   if ( (IsStructuralDeck(deckType) && // the deck is structural
         compositeDeckIntervalIdx <= intervalIdx && // interval at or after deck is composite
         0 < Weff*Dslab) // the geometry of the bridge is good and the deck actually has area over this girder
      )
   {
      pgsTypes::HaunchAnalysisSectionPropertiesType hatype = pSectProp->GetHaunchAnalysisSectionPropertiesType();
      // Determine whether haunch is required and its depth
      if ( bPositiveMoment && hatype==pgsTypes::hspZeroHaunch )
      {
         // No haunch. Put the bottom center of the deck rectangle right on the top center of the beam
         problem.HaunchDepth = 0; // not modeling haunch buildup for positive moment
      }
      else
      {
        // put slab in correct location to account for additional moment arm due to haunch depth
        Float64 haunch_depth; // aka, top_girder_to_bottom_slab

        if (!bPositiveMoment && hatype != pgsTypes::hspDetailedDescription)
        {
           // Until 4/2018, the haunch depth for negative moment capacity was always computed using the computed excess camber
           // Retain this behavior and extend it to pgsTypes::hspFillet
           Float64 top_girder_to_top_slab = pBridge->GetTopSlabToTopGirderChordDistance(poi); // does not account for camber
           GET_IFACE(ICamber, pCamber);
           Float64 excess_camber = pCamber->GetExcessCamber(poi, pgsTypes::CreepTime::Max, pConfig);
           haunch_depth = top_girder_to_top_slab - Dslab - excess_camber;
        }
        else
        {
           // for the other cases, use the assumed excess camber and roadway from the wbfl model
           ATLASSERT(hatype==pgsTypes::hspDetailedDescription || hatype==pgsTypes::hspConstFilletDepth);
           GET_IFACE(ISectionProperties,pSectProps);

           haunch_depth = pSectProps->GetStructuralHaunchDepth(poi, hatype);
        }

        // don't allow negative haunch depths
        if ( haunch_depth < 0 )
        {
           haunch_depth = 0;
        }

        problem.HaunchDepth = haunch_depth;
      }

      auto ssSlab = CreateSlabMaterial(intervalIdx);

      // Get slab shape in girder coordinates
      GET_IFACE_NOCHECK(IGirder, pGirder);
      CComPtr<IShape> shapeDeck;
      pShapes->GetSlabAnalysisShape(intervalIdx, poi, problem.HaunchDepth, pBridge->IsAsymmetricGirder(segmentKey) && IsZero(pGirder->GetOrientation(segmentKey)), &shapeDeck);

      auto deck_initial_strain = GetDeckInitialStrain(intervalIdx, poi, Dslab, problem.HaunchDepth, bPositiveMoment);

      CComQIPtr<IXYPosition> posDeck(shapeDeck);
      // if this is positive moment and we have a deck, the extreme compression point is top center
      if (bPositiveMoment)
      {
         problem.CompressionPoint = locate(posDeck, lpTopCenter);

         // for positive moments, the deck is on top of the girder so
         // the deck is furthest from the neutral axis and it's compression strain limit
         // is what we want
         problem.CompressionStrainLimit = ssSlab->GetStrainLimits().first;
      }
      else
      {
         pntTension = locate(posDeck, lpTopCenter);
      }

      AddConcreteShape(*section, _T("Deck"), shapeDeck, ssSlab, nullptr, deck_initial_strain);
      problem.DeckShapeIndex = section->GetShapeCount() - 1;

      // deck rebar if this is for negative moment
      if ( !bPositiveMoment )
      {
#pragma Reminder("UPDATE: use the correct location of deck mat rebar")
         // NOTE: The value return from GetCoverTop/BottomMat() is the raw input. The raw input
         // is the cover to the center of the lump sum input and the CLEAR COVER to the individual bar input.
         // The CG of the individual and lump sum input are not at the same location.
         // Use the GetTop/BottomMatLocation() function to get the CG location measured from the bottom of the deck.
         // 
         // NOTE: NOTE: NOTE *****!!!!!!******!!!!
         // 
         // Don't make this change until all of the regression tests from the 2.x PGSuper branch are validated
         // This change will slightly alter the negative moment capacity results. We don't want to be dealing with
         // changed results while doing the initial validating.
         //
         // THIS MUST BE ONE OF THE LAST CHANGES TO MAKE BEFORE MOVING EVERYTHING TO THE 3.0 BRANCH
         GET_IFACE(ILongRebarGeometry, pRebarGeom);
         Float64 AsTop = pRebarGeom->GetAsTopMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);

         auto ssSlabRebar = CreateSlabRebarMaterial();

         if ( !IsZero(AsTop) )
         {
            Float64 coverTop = pRebarGeom->GetCoverTopMat();
            
            // the center of the rebar is below the top of the deck rectangle by the cover amount.
            // center it horizontally
            WBFL::Geometry::Point2d pntBar = locate(posDeck, lpTopCenter);
            pntBar.Offset(0, -coverTop);
            add_reinforcement(_T("Top Mat Deck Rebar"), AsTop, pntBar, ssSlabRebar, ssSlab, 0.0);
         }

         Float64 AsBottom = pRebarGeom->GetAsBottomMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
         if ( !IsZero(AsBottom) )
         {
            Float64 coverBottom = pRebarGeom->GetCoverBottomMat();

            // the center of the rebar is above the bottom of the deck rectangle by the cover amount.
            // center it horizontally
            WBFL::Geometry::Point2d pntBar = locate(posDeck, lpTopCenter);
            pntBar.Offset(0, -Dslab + coverBottom);
            add_reinforcement(_T("Bottom Mat Deck Rebar"), AsBottom, pntBar, ssSlabRebar, ssSlab, 0.0);
         }
      }
   }
   else
   {
      // no deck, or deck is not composite or installed yet
      problem.HaunchDepth = 0.0;
   }

   // so far, dt is measured from top of girder (if positive moment)
   // since we have a deck, add Dslab+Haunch so that dt is measured from top of slab
   // If dt is zero, there wasn't any reinforcement so don't add Dslab
   if (bPositiveMoment && !IsZero(dt))
   {
      dt += Dslab +(problem.HaunchDepth);
   }

   // measure from bottom of beam to top of deck to get height
   problem.Height = pntTension.Distance(problem.CompressionPoint);
   problem.DepthToExtremeTensionLayer = dt;

   return problem;
}

const MINMOMENTCAPDETAILS* pgsMomentCapacityEngineer::ValidateMinMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi,  bool bPositiveMoment) const
{
   ATLASSERT(poi.GetID() != INVALID_ID);

   std::map<PoiIDType, MINMOMENTCAPDETAILS>* pMap;

   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();

   pMap = (intervalIdx < compositeIntervalIdx) ? &m_NonCompositeMinMomentCapacity[bPositiveMoment]
      : &m_CompositeMinMomentCapacity[bPositiveMoment];

   auto found = pMap->find(poi.GetID());
   if (found != pMap->end())
   {
      return &((*found).second); // capacities have already been computed
   }

   MINMOMENTCAPDETAILS mmcd;
   ComputeMinMomentCapacity(intervalIdx, poi, bPositiveMoment, &mmcd);

   auto retval = pMap->insert(std::make_pair(poi.GetID(), mmcd));
   return &((*(retval.first)).second);
}

const CRACKINGMOMENTDETAILS* pgsMomentCapacityEngineer::ValidateCrackingMoments(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   ATLASSERT(poi.GetID() != INVALID_ID);

   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();

   auto pMap = (intervalIdx < compositeIntervalIdx) ? const_cast<CrackingMomentContainer*>(&m_NonCompositeCrackingMoment[bPositiveMoment]) : const_cast<CrackingMomentContainer*>(&m_CompositeCrackingMoment[bPositiveMoment]);
   const CRACKINGMOMENTDETAILS* pMcrDetails = nullptr;

   auto found = pMap->find(poi.GetID());
   if (found != pMap->end())
   {
      pMcrDetails = &((*found).second); // capacities have already been computed
   }

   if (pMcrDetails == nullptr)
   {
      CRACKINGMOMENTDETAILS cmd;
      ComputeCrackingMoment(intervalIdx, poi, bPositiveMoment, &cmd);

      auto retval = pMap->insert(std::make_pair(poi.GetID(), cmd));
      pMcrDetails = &((*(retval.first)).second);
   }

   return pMcrDetails;
}

const MOMENTCAPACITYDETAILS* pgsMomentCapacityEngineer::ValidateMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const GDRCONFIG* pConfig) const
{
   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   MOMENTCAPACITYDETAILS mcd = ComputeMomentCapacity(intervalIdx, poi, bPositiveMoment, pConfig);

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();

   if (pConfig)
   {
      return StoreMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, mcd, intervalIdx < compositeIntervalIdx ? m_TempNonCompositeMomentCapacity[bPositiveMoment] : m_TempCompositeMomentCapacity[bPositiveMoment]);
   }
   else
   {
      return StoreMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, mcd, intervalIdx < compositeIntervalIdx ? m_NonCompositeMomentCapacity[bPositiveMoment] : m_CompositeMomentCapacity[bPositiveMoment]);
   }
}

pgsPointOfInterest pgsMomentCapacityEngineer::GetEquivalentPointOfInterest(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const
{
   const CGirderKey& girderKey = poi.GetSegmentKey();

   GET_IFACE(IPointOfInterest, pPOI);
   Float64 Xg = pPOI->ConvertPoiToGirderCoordinate(poi);

   pgsPointOfInterest search_poi(poi);

   GET_IFACE(IGirder, pGirder);

   // check for symmetry
   if (pGirder->IsSymmetric(intervalIdx, girderKey))
   {
      GET_IFACE(IBridge, pBridge);
      Float64 girder_length = pBridge->GetGirderLength(girderKey);

      if (girder_length / 2 < Xg)
      {
         // we are past mid-point of a symmetric girder
         // get the poi that is a mirror about the centerline of the girder

         Xg = girder_length - Xg;
         search_poi = pPOI->ConvertGirderCoordinateToPoi(girderKey, Xg);

         if (search_poi.GetID() == INVALID_ID) // a symmetric POI was not actually found
         {
            search_poi = poi;
         }
      }
   }

   return search_poi;
}

const MOMENTCAPACITYDETAILS* pgsMomentCapacityEngineer::GetCachedMomentCapacity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment,const GDRCONFIG* pConfig) const
{
   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   // if the stored config is not equal to the requesting config, flush all the cached results
   if (pConfig && !pConfig->IsFlexuralDataEqual(m_TempGirderConfig))
   {
      m_TempNonCompositeMomentCapacity[0].clear();
      m_TempNonCompositeMomentCapacity[1].clear();

      m_TempCompositeMomentCapacity[0].clear();
      m_TempCompositeMomentCapacity[1].clear();

      m_TempGirderConfig = *pConfig;

      return nullptr;
   }

   GET_IFACE(IIntervals, pIntervals);
   IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();

   if (pConfig)
   {
      return GetStoredMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, intervalIdx < compositeIntervalIdx ? m_TempNonCompositeMomentCapacity[bPositiveMoment] : m_TempCompositeMomentCapacity[bPositiveMoment]);
   }
   else
   {
      return GetStoredMomentCapacityDetails(intervalIdx, poi, bPositiveMoment, intervalIdx < compositeIntervalIdx ? m_NonCompositeMomentCapacity[bPositiveMoment] : m_CompositeMomentCapacity[bPositiveMoment]);
   }
}

const MOMENTCAPACITYDETAILS* pgsMomentCapacityEngineer::GetStoredMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const MomentCapacityDetailsContainer& container) const
{
   // if the beam has some symmetry, we can use the results for another poi...
   // get the equivalent, mirrored POI

   // don't do this for negative moment... the symmetry check just isn't working right


   pgsPointOfInterest search_poi((bPositiveMoment ? GetEquivalentPointOfInterest(intervalIdx, poi) : poi));

   // if this is a real POI, then see if we've already computed results
   if (search_poi.GetID() != INVALID_ID)
   {
      auto found = container.find(search_poi.GetID());
      if (found != container.end())
      {
         return &((*found).second); // capacities have already been computed
      }
   }

   return nullptr;
}

const MOMENTCAPACITYDETAILS* pgsMomentCapacityEngineer::StoreMomentCapacityDetails(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bPositiveMoment, const MOMENTCAPACITYDETAILS& mcd, MomentCapacityDetailsContainer& container) const
{
   // if the beam has some symmetry, we can use the results for another poi...
   // get the equivalent, mirrored POI

   pgsPointOfInterest search_poi((bPositiveMoment ? GetEquivalentPointOfInterest(intervalIdx, poi) : poi));

   auto retval = container.insert(std::make_pair(search_poi.GetID(), mcd));

   // insert failed
   if (!retval.second)
   {
      // this shouldn't be happening unless we are out of memory or something really bad like that
      // if there is already something stored with 'key' the insert will fail and that is
      // bad because it indicates a bug elsewhere
      ATLASSERT(false);
      return nullptr;
   }


   return &((*(retval.first)).second);
}

void pgsMomentCapacityEngineer::InvalidateMomentCapacity()
{
   for (int i = 0; i < 2; i++)
   {
      m_NonCompositeMomentCapacity[i].clear();
      m_CompositeMomentCapacity[i].clear();
      m_NonCompositeCrackingMoment[i].clear();
      m_CompositeCrackingMoment[i].clear();
      m_NonCompositeMinMomentCapacity[i].clear();
      m_CompositeMinMomentCapacity[i].clear();
   }
}

void pgsMomentCapacityEngineer::InvalidateCrackingMoments()
{
   for (int i = 0; i < 2; i++)
   {
      m_NonCompositeCrackingMoment[i].clear();
      m_CompositeCrackingMoment[i].clear();
   }
}

void pgsMomentCapacityEngineer::InvalidateMinMomentCapacity()
{
   for (int i = 0; i < 2; i++)
   {
      m_NonCompositeMinMomentCapacity[i].clear();
      m_CompositeMinMomentCapacity[i].clear();
   }
}

void pgsMomentCapacityEngineer::InvalidateCrackedSectionDetails()
{
   for (int i = 0; i < 2; i++)
   {
      m_CrackedSectionDetails[i].clear();
   }
}

const CRACKEDSECTIONDETAILS* pgsMomentCapacityEngineer::ValidateCrackedSectionDetails(const pgsPointOfInterest& poi, bool bPositiveMoment) const
{
   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   int idx = (bPositiveMoment ? 0 : 1);
   if (poi.GetID() != INVALID_ID)
   {
      auto found = m_CrackedSectionDetails[idx].find(poi.GetID());

      if (found != m_CrackedSectionDetails[idx].end())
      {
         return &((*found).second); // cracked section has already been computed
      }
   }

   GET_IFACE(IEAFProgress, pProgress);
   WBFL::EAF::AutoProgress ap(pProgress);

   GET_IFACE(IEAFDisplayUnits, pDisplayUnits);
   std::_tostringstream os;
   os << _T("Analyzing cracked section for ") << SEGMENT_LABEL(segmentKey)
      << _T(" at ") << (LPCTSTR)FormatDimension(poi.GetDistFromStart(), pDisplayUnits->GetSpanLengthUnit())
      << _T(" from start of girder") << std::ends;

   pProgress->UpdateMessage(os.str().c_str());

   CRACKEDSECTIONDETAILS csd;
   AnalyzeCrackedSection(poi, bPositiveMoment, &csd);

   auto retval = m_CrackedSectionDetails[idx].insert(std::make_pair(poi.GetID(), csd));
   return &((*(retval.first)).second);
}

bool pgsMomentCapacityEngineer::IsDiaphragmConfined(const pgsPointOfInterest& poi) const
{
   // LRFD 5.12.3.3.10 (5.14.1.1.10) says we can use the girder concrete strength at the intermediate diaphragm if the
   // diaphragm is confined by the girder ends and the diaphragm extends beyond the girders.
   GET_IFACE(IPointOfInterest, pPoi);
   PierIndexType pierIdx = pPoi->GetPier(poi);
   ATLASSERT(pierIdx != INVALID_INDEX);

   if (pierIdx == INVALID_INDEX)
      return false;

   GET_IFACE(IBridge, pBridge);
   pgsTypes::BoundaryConditionType bc = pBridge->GetBoundaryConditionType(pierIdx);
   if (!IsContinuousBoundaryCondition(bc))
      return false; // boundary condition must be continuous

   GroupIndexType backGroupIdx, aheadGroupIdx;
   pBridge->GetGirderGroupIndex(pierIdx, &backGroupIdx, &aheadGroupIdx);


   // First check that the diaphragm extends beyond the piers

   // 1) Get the diaphragm width
   Float64 Wb, Hb, Wa, Ha;
   pBridge->GetPierDiaphragmSize(pierIdx, pgsTypes::Back, &Wb, &Hb);
   pBridge->GetPierDiaphragmSize(pierIdx, pgsTypes::Ahead, &Wa, &Ha);
   Float64 W = Wb + Wa;

   // 2) Get the distance between girder ends
   GirderIndexType nGirdersBack = pBridge->GetGirderCount(backGroupIdx);
   GirderIndexType nGirdersAhead = pBridge->GetGirderCount(aheadGroupIdx);
   GirderIndexType nGirders = Max(nGirdersBack, nGirdersAhead);
   SegmentIndexType nSegmentsBack = pBridge->GetSegmentCount(backGroupIdx, 0);
   GirderIndexType gdrIdx = poi.GetSegmentKey().girderIndex;
   GirderIndexType backGdrIdx = (nGirdersBack <= gdrIdx ? nGirdersBack - 1 : gdrIdx);
   GirderIndexType aheadGdrIdx = (nGirdersAhead <= gdrIdx ? nGirdersAhead - 1 : gdrIdx);
   CSegmentKey backSegmentKey(backGroupIdx, backGdrIdx,nSegmentsBack-1);
   CSegmentKey aheadSegmentKey(aheadGroupIdx, aheadGdrIdx,0);

   GET_IFACE(IGirder, pGirder);
   Float64 dummy, backEndDist, backBrgOffset, aheadEndDist, aheadBrgOffset;
   pGirder->GetSegmentEndDistance(backSegmentKey, &dummy, &backEndDist);
   pGirder->GetSegmentBearingOffset(backSegmentKey, &dummy, &backBrgOffset);
   pGirder->GetSegmentEndDistance(aheadSegmentKey, &aheadEndDist, &dummy);
   pGirder->GetSegmentBearingOffset(aheadSegmentKey, &aheadBrgOffset, &dummy);

   // clear distance between ends of girders on back/ahead side of pier
   Float64 end_to_end_of_girders = backBrgOffset - backEndDist + aheadBrgOffset - aheadEndDist;

   // the width of the diaphragm must be wider than end_to_end_of_girders by some margin to
   // say that the diaphragm extends beyond the piers. We'll use 5%

   if (::IsLE(W, 1.05*end_to_end_of_girders))
      return false; // diaphragm width is not 5% more than the end to end distance between girders

   // OK... diaphragm extends beyond the girders

   // Now, check that the girders confine the diaphragm concrete.
   // We will consider the diaphragm concrete confined if the girder framing on
   // both sides of the pier nearly aligned. Project the girder lines onto
   // the centerline of the pier. If the distance between the points where the 
   // girder lines intersect the CL pier line is less 5% of the bottom width
   // of the girders, we will consider them to be aligned and confining
   // the diaphragm concrete. If the girders on either side of the pier
   // have different bottom widths, we'll base the 5% on the lessor bottom width

   CComPtr<IPoint2d> pntPier1, pntEnd1, pntBrg1, pntBrg2, pntEnd2, pntPier2;
   pGirder->GetSegmentEndPoints(backSegmentKey, pgsTypes::pcLocal, &pntPier1, &pntEnd1, &pntBrg1, &pntBrg2, &pntEnd2, &pntPier2);
   CComPtr<IPoint2d> pntA(pntPier2);

   pntPier1.Release();
   pntEnd1.Release();
   pntBrg1.Release();
   pntBrg2.Release();
   pntEnd2.Release();
   pntPier2.Release();
   pGirder->GetSegmentEndPoints(aheadSegmentKey, pgsTypes::pcLocal, &pntPier1, &pntEnd1, &pntBrg1, &pntBrg2, &pntEnd2, &pntPier2);
   CComPtr<IPoint2d> pntB(pntPier1);

   Float64 dist;
   pntA->DistanceEx(pntB, &dist);

   PoiList vPoi;
   pPoi->GetPointsOfInterest(backSegmentKey, POI_END_FACE, &vPoi);
   ATLASSERT(vPoi.size() == 1);
   pgsPointOfInterest poiA = vPoi.front();
   vPoi.clear();
   pPoi->GetPointsOfInterest(aheadSegmentKey, POI_START_FACE, &vPoi);
   ATLASSERT(vPoi.size() == 1);
   pgsPointOfInterest poiB = vPoi.front();

   Float64 Wb_a = pGirder->GetBottomWidth(poiA);
   Float64 Wb_b = pGirder->GetBottomWidth(poiB);
   Float64 W_bot = Min(Wb_a, Wb_b);

   if (0.05*W_bot < dist)
   {
      return false;
   }

   // there is not sufficient evidence or guidance at this time (Jan 2023) to support using the UHPC concrete strength
   // as the diaphragm concrete strength per 5.12.3.3.10
   GET_IFACE(IMaterials, pMaterials);
   if (::IsUHPC(pMaterials->GetSegmentConcreteType(backSegmentKey)) || ::IsUHPC(pMaterials->GetSegmentConcreteType(aheadSegmentKey)))
   {
      return false;
   }

   return true;
}





pgsMomentCapacityEngineer::pgsBondTool::pgsBondTool(std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,const GDRCONFIG* pConfig)
{
   m_pBroker    = pBroker;
   m_Poi        = poi;

   const CSegmentKey& segmentKey = poi.GetSegmentKey();
   GET_IFACE(IBridge, pBridge);

   m_pConfig = pConfig;

   m_GirderLength = pBridge->GetSegmentLength(segmentKey);

   m_DistFromStart = m_Poi.GetDistFromStart();

   GET_IFACE(IPointOfInterest,pPoi);
   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_ERECTED_SEGMENT, &vPoi);
   ASSERT( vPoi.size() == 1 );
   m_PoiMidSpan = vPoi.front();

   /////// -- NOTE -- //////
   // Development length, and hence the development length adjustment factor, require the result
   // of a moment capacity analysis. fps is needed to compute development length, yet, development
   // length is needed to adjust the effectiveness of the strands for moment capacity analysis.
   //
   // This causes a circular dependency. However, the development length calculation only needs
   // fps for the capacity at the mid-span section. Unless the bridge is extremely short, the
   // strands will be fully developed at mid-span.
   //
   // If the poi is around mid-span, assume a development length factor of 1.0 otherwise compute it.
   //
   Float64 fra = 0.25; // 25% either side of centerline
   m_bNearMidSpan = false;
   if ( InRange(fra*m_GirderLength,m_DistFromStart,(1-fra)*m_GirderLength))
   {
      m_bNearMidSpan = true;
   }
}

Float64 pgsMomentCapacityEngineer::pgsBondTool::GetTransferLengthFactor(StrandIndexType strandIdx, pgsTypes::StrandType strandType) const
{
   GET_IFACE(IPretensionForce, pPrestressForce);
   return pPrestressForce->GetTransferLengthAdjustment(m_Poi, strandType, pgsTypes::TransferLengthType::Maximum, strandIdx, m_pConfig);
}

Float64 pgsMomentCapacityEngineer::pgsBondTool::GetDevelopmentLengthFactor(StrandIndexType strandIdx,pgsTypes::StrandType strandType) const
{
   GET_IFACE(IStrandGeometry, pStrandGeometry);

   // NOTE: More tricky code here (see note above)
   //
   // If we have a section that isn't near mid-span, we have to compute a bond factor. The bond factor is
   // a function of development length and development length needs fps and fpe which are computed in the
   // moment capacity analysis... again, circular dependency here.
   //
   // To work around this, the bond factors for moment capacity analysis are computed based on fps and fpe
   // at mid span.
   Float64 development_length_factor = 1.0;
   bool bIsExtendedStrand = pStrandGeometry->IsExtendedStrand(m_Poi, strandIdx, strandType, m_pConfig);

   if ( !m_bNearMidSpan && !bIsExtendedStrand)
   {
      bool bDebonded = IsDebonded(strandIdx,strandType);

      GET_IFACE(IPretensionForce, pPrestressForce);
      auto pDevLength = pPrestressForce->GetDevelopmentLengthDetails(m_PoiMidSpan,strandType,bDebonded, m_pConfig);

      Float64 fps = pDevLength->GetFps();
      Float64 fpe = pDevLength->GetFpe();

      development_length_factor = pPrestressForce->GetDevelopmentLengthAdjustment(m_Poi,strandIdx,strandType,fps,fpe, m_pConfig);
   }

   return development_length_factor;
}

bool pgsMomentCapacityEngineer::pgsBondTool::IsDebonded(StrandIndexType strandIdx,pgsTypes::StrandType strandType) const
{
   GET_IFACE(IStrandGeometry, pStrandGeom);
   Float64 Lstart, Lend;
   const CSegmentKey& segmentKey = m_Poi.GetSegmentKey();
   bool bIsDebonded = pStrandGeom->IsStrandDebonded(segmentKey, strandIdx, strandType, m_pConfig, &Lstart, &Lend);
   if (bIsDebonded)
   {
      // the strand has debonding, but is it bonded at our location?
      if (Lstart <= m_DistFromStart && m_DistFromStart <= Lend)
      {
         bIsDebonded = false;
      }
   }

   return bIsDebonded;
}


void pgsMomentCapacityEngineer::ModelShape(GeneralSection& section, IShape* pShape, std::shared_ptr<const StressStrainModel> material, std::shared_ptr<const WBFL::Geometry::Plane3d> initialStrain, bool bIsVoid) const
{
   CComQIPtr<ICompositeShape> compShape(pShape);
   if (compShape)
   {
      IndexType shapeCount;
      compShape->get_Count(&shapeCount);

      for (IndexType idx = 0; idx < shapeCount; idx++)
      {
         CComPtr<ICompositeShapeItem> csItem;
         compShape->get_Item(idx, &csItem);

         CComPtr<IShape> shape;
         csItem->get_Shape(&shape);

         VARIANT_BOOL bVoid;
         csItem->get_Void(&bVoid);

         ModelShape(section, shape, material, initialStrain, bVoid == VARIANT_TRUE);
      } // next shape
   }
   else
   {
      // beam shape isn't composite so just add it
      if (bIsVoid)
      {
         // void shape... use only a background material (backgrounds are subtracted)
         AddConcreteShape(section, _T("Void"), pShape, nullptr, material, initialStrain);
      }
      else
      {
         AddConcreteShape(section, _T("Girder"), pShape, material, nullptr, initialStrain, true);
      }
   }
}
