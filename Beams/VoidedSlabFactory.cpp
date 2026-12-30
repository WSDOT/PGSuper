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

// VoidedSlabFactory.cpp : Implementation of CVoidedSlabFactory
#include "stdafx.h"
#include "Beams.h"
#include "resource.h"
#include <Plugins\Beams.h>
#include <Plugins\BeamFamilyCLSID.h>
#include "VoidedSlabFactory.h"
#include <Beams/IBeamDistFactorEngineer.h>
#include <Beams/VoidedSlabDistFactorEngineer.h>
#include "TxDOTSpreadSlabBeamDistFactorEngineer.h"
#include <Beams/UBeamDistFactorEngineer.h>
#include <Beams/PsBeamLossEngineer.h>
#include <Beams/TimeStepLossEngineer.h>
#include <GeomModel\PrecastBeam.h>
#include <MathEx.h>
#include <sstream>
#include <algorithm>

#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include <EAF/EAFStatusCenter.h>
#include <IFace\Intervals.h>

#include <Beams\Helper.h>

#include <PgsExt\StatusItem.h>
#include <PgsExt/PoiMgr.h>

#include <PsgLib\BridgeDescription2.h>
#include <psgLib/SectionPropertiesCriteria.h>
#include <psgLib/SpecificationCriteria.h>
#include <psgLib/SpecLibraryEntry.h>
#include <psgLib/GirderLibraryEntry.h>
#include <System\XStructuredLoad.h>

#include <GenericBridgeModel/GenericBridgeModel.h>
#include <Beams/SegmentFactory.h>
#include <Beams/HarpedStrandMoverFactory.h>

using namespace PGS::Beams;

INIT_BEAM_FACTORY_SINGLETON(VoidedSlabFactory)

VoidedSlabFactory::VoidedSlabFactory() : BeamFactory()
{
   // Initialize with default values... This are not necessarily valid dimensions
   m_DimNames.emplace_back(_T("H"));
   m_DimNames.emplace_back(_T("W"));
   m_DimNames.emplace_back(_T("Void_Diameter"));
   m_DimNames.emplace_back(_T("Void_Spacing"));
   m_DimNames.emplace_back(_T("Number_of_Voids"));
   m_DimNames.emplace_back(_T("Jmax"));

   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(18.0,WBFL::Units::Measure::Inch)); // H
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(48.0,WBFL::Units::Measure::Inch)); // W
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(10.0,WBFL::Units::Measure::Inch)); // Void Diameter
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.5,WBFL::Units::Measure::Inch)); // Void Spacing
   m_DefaultDims.emplace_back(3);                                           // Number of Voids
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Inch));  // Max Joint Spacing

   // SI Units
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H 
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Void Diameter
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Void Spacing
   m_DimUnits[0].emplace_back((const WBFL::Units::Length*)BFDIMUNITSCALAR); // Number of Voids
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Max joint size

   // US Units
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H 
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Void Diameter
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Void Spacing
   m_DimUnits[1].emplace_back((const WBFL::Units::Length*)BFDIMUNITSCALAR);               // Number of Voids
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Max joint size
}

void VoidedSlabFactory::DimensionAndPositionBeam(const BeamFactory::Dimensions& dimensions, WBFL::Geometry::VoidedSlab& beam) const
{
   Float64 H, W, D, S, J;
   WebIndexType N;
   GetDimensions(dimensions, H, W, D, S, N, J);

   beam.SetHeight(H);
   beam.SetWidth(W);
   beam.SetVoidDiameter(D);
   beam.SetVoidSpacing(S);
   beam.SetVoidCount(N);

   beam.Offset(0, -beam.GetHeight()); // top center at (0,0)
}

std::unique_ptr<WBFL::GenericBridge::GirderSection> VoidedSlabFactory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::Dimensions& dimensions, Float64 overallHeight, Float64 bottomFlangeDepth) const
{
   WBFL::Geometry::VoidedSlab beam;
   DimensionAndPositionBeam(dimensions, beam);

   return std::make_unique<WBFL::GenericBridge::VoidedSlabSection>(beam);
}

std::unique_ptr<WBFL::GenericBridge::GirderSegment> VoidedSlabFactory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description) const
{
   return CreatePrismaticSegment(*this, pBroker, description);
}

Float64 VoidedSlabFactory::GetSegmentHeight(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs) const
{
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   Float64 H = GetDimension(dimensions, _T("H"));
   return H;
}

void VoidedSlabFactory::LayoutSectionChangePointsOfInterest(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,pgsPoiMgr* pPoiMgr) const
{
   // This is a prismatic beam so only add section change POI at the start and end of the beam
   GET_IFACE2(pBroker,IBridge,pBridge);
   Float64 gdrLength = pBridge->GetSegmentLength(segmentKey);

   pgsPointOfInterest poiStart(segmentKey,0.00,   POI_SECTCHANGE_RIGHTFACE );
   pgsPointOfInterest poiEnd(segmentKey,gdrLength,POI_SECTCHANGE_LEFTFACE  );

   VERIFY(pPoiMgr->AddPointOfInterest(poiStart) != INVALID_ID);
   VERIFY(pPoiMgr->AddPointOfInterest(poiEnd) != INVALID_ID);
}

std::unique_ptr<DistFactorEngineer> VoidedSlabFactory::CreateDistFactorEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const pgsTypes::SupportedBeamSpacing* pSpacingType,const pgsTypes::SupportedDeckType* pDeckType, const pgsTypes::AdjacentTransverseConnectivity* pConnect) const
{
   GET_IFACE2(pBroker, IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();

   // use passed value if not null
   pgsTypes::SupportedDeckType deckType = (pDeckType!=nullptr) ? *pDeckType : pDeck->GetDeckType();
   pgsTypes::SupportedBeamSpacing spacingType = (pSpacingType!=nullptr) ? *pSpacingType : pBridgeDesc->GetGirderSpacingType();

   if (spacingType==pgsTypes::sbsUniformAdjacent || spacingType==pgsTypes::sbsGeneralAdjacent || spacingType==pgsTypes::sbsConstantAdjacent)
   {
      return std::make_unique<VoidedSlabDistFactorEngineer>(pBroker,statusGroupID);
   }
   else
   {
      GET_IFACE2(pBroker, ILibrary,       pLib);
      GET_IFACE2(pBroker, ISpecification, pSpec);
      const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
      const auto& live_load_distribution_criteria = pSpecEntry->GetLiveLoadDistributionCriteria();

      auto lldf_method = live_load_distribution_criteria.LldfMethod;
      if (lldf_method == pgsTypes::LiveLoadDistributionFactorMethod::TxDOT)
      {
         return std::make_unique<TxDOTSpreadSlabBeamDistFactorEngineer>(pBroker, statusGroupID);
      }
      else
      {
         // this is a type b section... type b's are the same as type c's which are U-beams
         ATLASSERT(deckType == pgsTypes::sdtCompositeCIP || deckType == pgsTypes::sdtCompositeSIP);

         return std::make_unique<UBeamDistFactorEngineer>(pBroker, statusGroupID, true, true);
      }
   }

   ATLASSERT(false);
   return nullptr;
}

std::unique_ptr<PsLossEngineerBase> VoidedSlabFactory::CreatePsLossEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const CGirderKey& girderKey) const
{
   GET_IFACE2(pBroker, ILossParameters, pLossParams);
   if ( pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP )
   {
      return std::make_unique<TimeStepLossEngineer>(pBroker,statusGroupID);
   }
   else
   {
      // depends on # of voids
      GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
      const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(girderKey.groupIndex);
      const GirderLibraryEntry* pGdrEntry = pGroup->GetGirder(girderKey.girderIndex)->GetGirderLibraryEntry();

      Float64 nVoids = pGdrEntry->GetDimension(_T("Number_of_Voids"));

      return std::make_unique<PsBeamLossEngineer>(nVoids == 0 ? PsBeamLossEngineer::BeamType::SolidSlab : PsBeamLossEngineer::BeamType::SingleT, pBroker, statusGroupID);
   }
}

std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> VoidedSlabFactory::CreateHarpedStrandMover(const BeamFactory::Dimensions& dimensions, Float64 Hg) const
{
   Float64 H,W,D,S,J;
   WebIndexType N;
   GetDimensions(dimensions,H,W,D,S,N,J);
   const Float64 depth = Hg < 0.0 ? H : Hg;
   if (N == 0) return CreateVerticalWebMover({ 0.0 }, W, depth);

   // the strands are beside the voids and between them
   auto mover = std::make_shared<WBFL::GenericBridge::HarpedStrandMover>();
   const Float64 edge = (W - (N - 1) * S - D) / 2;
   const Float64 Xedge = (W - edge) / 2;
   AddVerticalWeb(*mover, -Xedge, edge, depth);
   AddVerticalWeb(*mover, Xedge, edge, depth);
   const Float64 gap = S - D;
   for (IndexType i = 0; i < N - 1; i++) AddVerticalWeb(*mover, -W / 2 + edge + D + gap / 2 + i * S, gap, depth);
   return mover;
}

const std::vector<std::_tstring>& VoidedSlabFactory::GetDimensionNames() const
{
   return m_DimNames;
}

const std::vector<Float64>& VoidedSlabFactory::GetDefaultDimensions() const
{
   return m_DefaultDims;
}

const std::vector<const WBFL::Units::Length*>& VoidedSlabFactory::GetDimensionUnits(bool bSIUnits) const
{
   return m_DimUnits[ bSIUnits ? 0 : 1 ];
}

void VoidedSlabFactory::ValidateDimensions(const BeamFactory::Dimensions& dimensions,bool bSI,WBFL::System::ValidationReport& report) const
{
   Float64 H,W,D,S,J;
   WebIndexType N;
   GetDimensions(dimensions,H,W,D,S,N,J);

   if ( H <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("Height must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("Width must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( N < 0.0 )
   {
      std::_tostringstream os;
      os << _T("Invalid Number of Voids");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
   else if (N == 0)
   {
      if ( D != 0.0 )
      {
         std::_tostringstream os;
         os << _T("Void Diameter Must Be Zero If No Voids");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( S != 0.0 )
      {
         std::_tostringstream os;
         os << _T("Invalid - Void Spacing Must Be Zero If No Voids");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }
   }
   else // (N > 0)
   {
      if ( D <= 0.0 )
      {
         std::_tostringstream os;
         os << _T("Void Diameter Must Be Greater Than Zero");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( D >= H )
      {
         std::_tostringstream os;
         os << _T("Void Diameter must be less than slab height");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if (N == 1)
      {
         if ( S != 0.0 )
         {
            std::_tostringstream os;
            os << _T("Invalid - Void Spacing Must Be Zero If Only One Void");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }

         if ( D >= W )
         {
            std::_tostringstream os;
            os << _T("Void Diameter must be less than slab width");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }

      }
      else // (N > 1)
      {
         if ( S < D )
         {
            std::_tostringstream os;
            os << _T("Void Spacing must be greater than Void Diameter");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }

         if ( W <= (N-1)*S + D)
         {
            std::_tostringstream os;
            os << _T("Slab must be wider than width occupied by voids");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }
      }
   }

   if ( J < 0.0 )
   {
      std::_tostringstream os;
      os << _T("Maximum joint size must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
}

void VoidedSlabFactory::SaveSectionDimensions(WBFL::System::IStructuredSave* pSave,const BeamFactory::Dimensions& dimensions) const
{
   pSave->BeginUnit(_T("VoidedSlabDimensions"),2.0);
   for(const auto& name : m_DimNames)
   {
      Float64 value = GetDimension(dimensions,name);
      pSave->Property(name.c_str(),value);
   }
   pSave->EndUnit();
}

BeamFactory::Dimensions VoidedSlabFactory::LoadSectionDimensions(WBFL::System::IStructuredLoad* pLoad) const
{
   Float64 parent_version;
   if (pLoad->GetParentUnit() == _T("GirderLibraryEntry"))
   {
      parent_version = pLoad->GetParentVersion();
   }
   else
   {
      parent_version = pLoad->GetVersion();
   }

   BeamFactory::Dimensions dimensions;

   Float64 dimVersion = 1.0;
   if ( 14 <= parent_version )
   {
      if (pLoad->BeginUnit(_T("VoidedSlabDimensions")))
      {
         dimVersion = pLoad->GetVersion();
      }
      else
      {
         THROW_LOAD(InvalidFileFormat, pLoad);
      }
   }

   for(const auto& name : m_DimNames)
   {
      Float64 value;
      if ( !pLoad->Property(name.c_str(),&value) )
      {
         // failed to read dimension value...
         
         // if this is before dimension data block version 2 and the
         // dimension is Jmax, the fail to read is expected
         if ( dimVersion < 2 && parent_version < 8.0 && name == _T("Jmax") )
         {
            value = 0.0; // set the default value
         }
         else
         {
            THROW_LOAD(InvalidFileFormat,pLoad);
         }
      }
      dimensions.emplace_back(name,value);
   }

   if (14 <= parent_version && !pLoad->EndUnit())
   {
      THROW_LOAD(InvalidFileFormat, pLoad);
   }

   return dimensions;
}

bool VoidedSlabFactory::IsPrismatic(const BeamFactory::Dimensions& dimensions) const
{
   return true;
}

bool VoidedSlabFactory::IsPrismatic(const CSegmentKey& segmentKey) const
{
   return true;
}

bool VoidedSlabFactory::IsSymmetric(const CSegmentKey& segmentKey) const
{
   return true;
}

std::_tstring VoidedSlabFactory::GetImage() const
{
   return std::_tstring(_T("VoidedSlab.jpg"));
}

std::_tstring VoidedSlabFactory::GetSlabDimensionsImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
      strImage = _T("VoidedSlab_Composite_CIP.gif");
      break;

   case pgsTypes::sdtCompositeSIP:
      strImage = _T("VoidedSlab_Composite_SIP.gif");
      break;

   case pgsTypes::sdtCompositeOverlay:
      strImage = _T("VoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtNone:
      strImage = _T("VoidedSlab_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring VoidedSlabFactory::GetPositiveMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
   case pgsTypes::sdtCompositeSIP:
      strImage =  _T("+Mn_SpreadVoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("+Mn_VoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtNone:
      strImage =  _T("+Mn_VoidedSlab_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring VoidedSlabFactory::GetNegativeMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
   case pgsTypes::sdtCompositeSIP:
      strImage =  _T("-Mn_SpreadVoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("-Mn_VoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtNone:
      strImage =  _T("-Mn_VoidedSlab_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring VoidedSlabFactory::GetShearDimensionsSchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
   case pgsTypes::sdtCompositeSIP:
      strImage =  _T("Vn_SpreadVoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("Vn_VoidedSlab_Composite.gif");
      break;

   case pgsTypes::sdtNone:
      strImage =  _T("Vn_VoidedSlab_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring VoidedSlabFactory::GetInteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();

   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
   case pgsTypes::sdtCompositeSIP:
      if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
         WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
      {
         strImage =  _T("SpreadVoidedSlab_Effective_Flange_Width_Interior_Girder_2008.gif");
      }
      else
      {
         strImage =  _T("SpreadVoidedSlab_Effective_Flange_Width_Interior_Girder.gif");
      }
      break;

   case pgsTypes::sdtCompositeOverlay:
      if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
         WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
      {
         return _T("VoidedSlab_Effective_Flange_Width_Interior_Girder_2008.gif");
      }
      else
      {
         return _T("VoidedSlab_Effective_Flange_Width_Interior_Girder.gif");
      }
      break;

   case pgsTypes::sdtNone:
   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring VoidedSlabFactory::GetExteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();

   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
   case pgsTypes::sdtCompositeSIP:
      if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
         WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
      {
         strImage =  _T("SpreadVoidedSlab_Effective_Flange_Width_Exterior_Girder_2008.gif");
      }
      else
      {
         strImage =  _T("SpreadVoidedSlab_Effective_Flange_Width_Exterior_Girder.gif");
      }
      break;

   case pgsTypes::sdtCompositeOverlay:
      if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
         WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
      {
         return _T("VoidedSlab_Effective_Flange_Width_Exterior_Girder_2008.gif");
      }
      else
      {
         return _T("VoidedSlab_Effective_Flange_Width_Exterior_Girder.gif");
      }
      break;

   case pgsTypes::sdtNone:
   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

CLSID VoidedSlabFactory::GetCLSID() const
{
   return CLSID_VoidedSlabFactory;
}

CLSID VoidedSlabFactory::GetFamilyCLSID() const
{
   return CLSID_SlabBeamFamily;
}

std::_tstring VoidedSlabFactory::GetPublisher() const
{
   return std::_tstring(_T("WSDOT"));
}

std::_tstring VoidedSlabFactory::GetPublisherContactInformation() const
{
   return std::_tstring(_T("http://www.wsdot.wa.gov/eesc/bridge"));
}

HINSTANCE VoidedSlabFactory::GetResourceInstance() const
{
   return _Module.GetResourceInstance();
}

LPCTSTR VoidedSlabFactory::GetImageResourceName() const
{
   return _T("VOIDEDSLAB");
}

HICON  VoidedSlabFactory::GetIcon()  const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   return ::LoadIcon(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDI_VOIDEDSLAB) );
}

void VoidedSlabFactory::GetDimensions(const BeamFactory::Dimensions& dimensions,
                                       Float64& H,
                                       Float64& W,
                                       Float64& D,
                                       Float64& S,
                                       WebIndexType& N,
                                       Float64& J) const
{
   H = GetDimension(dimensions,_T("H"));
   W = GetDimension(dimensions,_T("W"));
   D = GetDimension(dimensions,_T("Void_Diameter"));
   S = GetDimension(dimensions,_T("Void_Spacing"));
   N = (WebIndexType)GetDimension(dimensions,_T("Number_of_Voids"));
   J = GetDimension(dimensions,_T("Jmax"));
}

Float64 VoidedSlabFactory::GetDimension(const BeamFactory::Dimensions& dimensions,
                                        const std::_tstring& name) const
{
   for ( const auto& dim : dimensions)
   {
      if (name == dim.first)
      {
         return dim.second;
      }
   }

   ATLASSERT(false); // should never get here
   return -99999;
}

pgsTypes::SupportedDeckTypes VoidedSlabFactory::GetSupportedDeckTypes(pgsTypes::SupportedBeamSpacing sbs) const
{
   pgsTypes::SupportedDeckTypes sdt;
   switch(sbs)
   {
   case pgsTypes::sbsUniform:
   case pgsTypes::sbsGeneral:
      sdt.push_back(pgsTypes::sdtCompositeCIP);
      sdt.push_back(pgsTypes::sdtCompositeSIP);
      break;

   case pgsTypes::sbsUniformAdjacent:
   case pgsTypes::sbsGeneralAdjacent:
      sdt.push_back(pgsTypes::sdtCompositeCIP);
      sdt.push_back(pgsTypes::sdtCompositeOverlay);
      //sdt.push_back(pgsTypes::sdtNonstructuralOverlay);
      sdt.push_back(pgsTypes::sdtNone);
      break;

   default:
      ATLASSERT(false);
   }
   return sdt;
}

pgsTypes::SupportedBeamSpacings VoidedSlabFactory::GetSupportedBeamSpacings() const
{
   pgsTypes::SupportedBeamSpacings sbs;
   sbs.push_back(pgsTypes::sbsUniformAdjacent);
   sbs.push_back(pgsTypes::sbsGeneralAdjacent);
   sbs.push_back(pgsTypes::sbsUniform);
   sbs.push_back(pgsTypes::sbsGeneral);

   return sbs;
}

bool VoidedSlabFactory::IsSupportedBeamSpacing(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::SupportedBeamSpacings sbs = GetSupportedBeamSpacings();
   auto found = std::find(sbs.cbegin(), sbs.cend(), spacingType);
   return found == sbs.end() ? false : true;
}

std::optional<BeamSpacing> VoidedSlabFactory::ConvertBeamSpacing(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedBeamSpacing spacingType, Float64 spacing) const
{
   BeamSpacing converted;
   if (spacingType == pgsTypes::sbsUniform)
   {
      // we have uniform spacing, but can only get here if there no deck... we actually want uniform adjacent
      converted.Type = pgsTypes::sbsUniformAdjacent;
      converted.Spacing = spacing;
      converted.TopWidth = 0.0;
      return converted;
   }
   else if (spacingType == pgsTypes::sbsGeneral)
   {
      // we have general spacing, but can only get here if there no deck... we actually want general adjacent
      converted.Type = pgsTypes::sbsGeneralAdjacent;
      converted.Spacing = spacing;
      converted.TopWidth = 0.0;
      return converted;
   }
   return std::nullopt;
}

pgsTypes::WorkPointLocations VoidedSlabFactory::GetSupportedWorkPointLocations(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::WorkPointLocations wpls;
   wpls.push_back(pgsTypes::wplTopGirder);
   wpls.push_back(pgsTypes::wplBottomGirder);

   return wpls;
}

bool VoidedSlabFactory::IsSupportedWorkPointLocation(pgsTypes::SupportedBeamSpacing spacingType, pgsTypes::WorkPointLocation wpType) const
{
   pgsTypes::WorkPointLocations sbs = GetSupportedWorkPointLocations(spacingType);
   auto found = std::find(sbs.cbegin(), sbs.cend(), wpType);
   return found == sbs.end() ? false : true;
}

std::vector<pgsTypes::GirderOrientationType> VoidedSlabFactory::GetSupportedGirderOrientation() const
{
   std::vector<pgsTypes::GirderOrientationType> types{ pgsTypes::Plumb, pgsTypes::StartNormal,pgsTypes::MidspanNormal,pgsTypes::EndNormal,pgsTypes::Balanced };
   return types;
}

bool VoidedSlabFactory::IsSupportedGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return true;
}

pgsTypes::GirderOrientationType VoidedSlabFactory::ConvertGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return orientation;
}

pgsTypes::SupportedDiaphragmTypes VoidedSlabFactory::GetSupportedDiaphragms() const
{
   pgsTypes::SupportedDiaphragmTypes diaphragmTypes;
   diaphragmTypes.push_back(pgsTypes::dtCastInPlace);
   return diaphragmTypes;
}

pgsTypes::SupportedDiaphragmLocationTypes VoidedSlabFactory::GetSupportedDiaphragmLocations(pgsTypes::DiaphragmType type) const
{
   pgsTypes::SupportedDiaphragmLocationTypes locations;
   switch(type)
   {
   case pgsTypes::dtCastInPlace :
      locations.push_back(pgsTypes::dltExternal);
      break;

   default:
      ATLASSERT(false);
   }

   return locations;
}

void VoidedSlabFactory::GetAllowableSpacingRange(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedDeckType sdt, pgsTypes::SupportedBeamSpacing sbs, Float64* minSpacing, Float64* maxSpacing) const
{
   *minSpacing = 0.0;
   *maxSpacing = 0.0;

   Float64 gw = GetDimension(dimensions,_T("W"));
   Float64 J  = GetDimension(dimensions,_T("Jmax"));

   if(sbs == pgsTypes::sbsUniform || sbs == pgsTypes::sbsGeneral)
   {
      *minSpacing = gw;
      *maxSpacing = MAX_GIRDER_SPACING;
   }
   else if(sbs == pgsTypes::sbsUniformAdjacent || sbs == pgsTypes::sbsGeneralAdjacent)
   {
      // for this spacing type, we have joint spacing... spacing range is the range of joint width
      *minSpacing = 0;
      *maxSpacing = J;
   }
   else
   {
      ATLASSERT(false); // shouldn't get here
   }
}

WebIndexType VoidedSlabFactory::GetWebCount(const BeamFactory::Dimensions& dimensions) const
{
   long nv = (long)GetDimension(dimensions,_T("Number_of_Voids"));
   return nv+1;
}

Float64 VoidedSlabFactory::GetBeamHeight(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("H"));
}

Float64 VoidedSlabFactory::GetBeamWidth(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("W"));
}

void VoidedSlabFactory::GetBeamTopWidth(const BeamFactory::Dimensions& dimensions, pgsTypes::MemberEndType endType, Float64* pLeftWidth, Float64* pRightWidth) const
{
   Float64 W = GetDimension(dimensions,_T("W"));

   Float64 top = W;
   top /= 2.0;

   *pLeftWidth = top;
   *pRightWidth = top;
}

bool VoidedSlabFactory::IsShearKey(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType) const
{
   return false;
}

void VoidedSlabFactory::GetShearKeyAreas(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const
{
   *uniformArea = 0.0;
   *areaPerJoint = 0.0;
}

bool VoidedSlabFactory::HasLongitudinalJoints() const
{
   return false;
}

bool VoidedSlabFactory::IsLongitudinalJointStructural(pgsTypes::SupportedDeckType deckType,pgsTypes::AdjacentTransverseConnectivity connectivity) const
{
   return false;
}

bool VoidedSlabFactory::HasTopFlangeThickening() const
{
   return false;
}

bool VoidedSlabFactory::CanPrecamber() const
{
   return false;
}

GirderIndexType VoidedSlabFactory::GetMinimumBeamCount() const
{
   return 1;
}

