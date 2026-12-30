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

// DeckedSlabBeamFactory.cpp : Implementation of CDeckedSlabBeamFactory
#include "stdafx.h"
#include "Beams.h"
#include "resource.h"
#include <Plugins\Beams.h>
#include <Plugins\BeamFamilyCLSID.h>
#include "DeckedSlabBeamFactory.h"
#include <Beams/IBeamDistFactorEngineer.h>
#include "MultiWebDistFactorEngineer.h"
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

#include <PsgLib\BridgeDescription2.h>
#include <PgsExt\StatusItem.h>
#include <PgsExt/PoiMgr.h>

#include <psgLib/SectionPropertiesCriteria.h>
#include <psgLib/SpecificationCriteria.h>
#include <psgLib/GirderLibraryEntry.h>
#include <System\XStructuredLoad.h>

#include <GenericBridgeModel/GenericBridgeModel.h>
#include <Beams/SegmentFactory.h>
#include <Beams/HarpedStrandMoverFactory.h>

using namespace PGS::Beams;

INIT_BEAM_FACTORY_SINGLETON(DeckedSlabBeamFactory)

DeckedSlabBeamFactory::DeckedSlabBeamFactory() :
   BeamFactory()
{
   // Initialize with default values... This are not necessarily valid dimensions
   m_DimNames.emplace_back(_T("A"));
   m_DimNames.emplace_back(_T("B"));
   m_DimNames.emplace_back(_T("C"));
   m_DimNames.emplace_back(_T("F"));
   m_DimNames.emplace_back(_T("W"));
   m_DimNames.emplace_back(_T("Tt"));
   m_DimNames.emplace_back(_T("Tb"));
   m_DimNames.emplace_back(_T("Jmax"));
   m_DimNames.emplace_back(_T("EndBlockLength"));

   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(77.75,WBFL::Units::Measure::Inch)); // A
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(9.0,WBFL::Units::Measure::Inch));   // B
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.0,WBFL::Units::Measure::Inch));  // C
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(1.75,WBFL::Units::Measure::Inch));  // F
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Inch));   // W
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(8.0,WBFL::Units::Measure::Inch));   // Tt
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(7.0,WBFL::Units::Measure::Inch));   // Tb
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Inch));   // Max Joint Spacing
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(36.0,WBFL::Units::Measure::Inch));  // End Block Length

   // SI Units
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // A 
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // B
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // F
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Tt
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Tb
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Max joint size
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // End Block Length

   // US Units
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // A 
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // B
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // F
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Tt
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Tb
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Max joint size
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // End Block Length
}

std::unique_ptr<WBFL::GenericBridge::GirderSection> DeckedSlabBeamFactory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::Dimensions& dimensions, Float64 overallHeight, Float64 bottomFlangeDepth) const
{
   WBFL::Geometry::DeckedSlabBeam beam;

   Float64 A,B,C,F,W,Tt,Tb,J,EndBlockLength;
   GetDimensions(dimensions,A,B,C,F,W,Tt,Tb,J,EndBlockLength);

   beam.SetA(A);
   beam.SetB(B);
   beam.SetC(C);
   beam.SetF(F);
   beam.SetW(W);
   beam.SetTt(Tt);
   beam.SetTb(Tb);

   beam.Offset(0, -beam.GetHeight()); // top center at (0,0)

   return std::make_unique<WBFL::GenericBridge::DeckedSlabBeamSection>(beam);
}

std::unique_ptr<WBFL::GenericBridge::GirderSegment> DeckedSlabBeamFactory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description) const
{
   const auto& dimensions = GetGirderDimensions(description);
   const auto endBlockLength = GetDimension(dimensions, _T("EndBlockLength"));
   const auto section = CreateGirderSection(pBroker, dimensions, -1, -1);
   auto beam = static_cast<const WBFL::GenericBridge::DeckedSlabBeamSection&>(*section).GetBeam();
   // the girders at the edges of the bridge don't have a shear key on the outside
   if (IsLeftExterior(description)) beam.SetLeftBlockout(false);
   if (IsRightExterior(description)) beam.SetRightBlockout(false);
   return std::make_unique<WBFL::GenericBridge::SolidEndBlockSegment>(GetSegmentLayout(description), WBFL::GenericBridge::DeckedSlabBeamSection(beam), description.Material, endBlockLength, endBlockLength);
}

Float64 DeckedSlabBeamFactory::GetSegmentHeight(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs) const
{
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   Float64 C = GetDimension(dimensions, _T("C"));
   Float64 Tt = GetDimension(dimensions, _T("Tt"));
   return C + Tt;
}

void DeckedSlabBeamFactory::LayoutSectionChangePointsOfInterest(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,pgsPoiMgr* pPoiMgr) const
{
   GET_IFACE2(pBroker,IBridge,pBridge);
   Float64 gdrLength = pBridge->GetSegmentLength(segmentKey);

   pgsPointOfInterest poiStart(segmentKey,0.00,   POI_SECTCHANGE_RIGHTFACE );
   pgsPointOfInterest poiEnd(segmentKey,gdrLength,POI_SECTCHANGE_LEFTFACE  );

   VERIFY(pPoiMgr->AddPointOfInterest(poiStart) != INVALID_ID);
   VERIFY(pPoiMgr->AddPointOfInterest(poiEnd) != INVALID_ID);

   // put section breaks just on either side of the end blocks/void interface
   GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const GirderLibraryEntry* pGdrEntry = pGroup->GetGirder(segmentKey.girderIndex)->GetGirderLibraryEntry();
   Float64 endBlockLength = pGdrEntry->GetDimension(_T("EndBlockLength"));

   if ( !IsZero(endBlockLength) )
   {
      pgsPointOfInterest poiLeftFace1(segmentKey, endBlockLength, POI_SECTCHANGE_LEFTFACE);
      pgsPointOfInterest poiRightFace1(segmentKey, endBlockLength, POI_SECTCHANGE_RIGHTFACE);
      PoiIDType poiID = pPoiMgr->AddPointOfInterest(poiLeftFace1);
      ATLASSERT(poiID != INVALID_ID);
      poiLeftFace1 = pPoiMgr->GetPointOfInterest(poiID);
      poiRightFace1.SetDistFromStart(poiLeftFace1.GetDistFromStart(),true);
      VERIFY(pPoiMgr->AddPointOfInterest(poiRightFace1) != INVALID_ID);

      pgsPointOfInterest poiRightFace2(segmentKey, gdrLength - endBlockLength, POI_SECTCHANGE_RIGHTFACE);
      pgsPointOfInterest poiLeftFace2(segmentKey, gdrLength - endBlockLength, POI_SECTCHANGE_LEFTFACE);
      poiID = pPoiMgr->AddPointOfInterest(poiRightFace2);
      ATLASSERT(poiID != INVALID_ID);
      poiRightFace2 = pPoiMgr->GetPointOfInterest(poiID);
      poiLeftFace2.SetDistFromStart(poiRightFace2.GetDistFromStart(),true);
      VERIFY(pPoiMgr->AddPointOfInterest(poiLeftFace2) != INVALID_ID);
   }
}

std::unique_ptr<DistFactorEngineer> DeckedSlabBeamFactory::CreateDistFactorEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const pgsTypes::SupportedBeamSpacing* pSpacingType,const pgsTypes::SupportedDeckType* pDeckType, const pgsTypes::AdjacentTransverseConnectivity* pConnect) const
{
   return std::make_unique<MultiWebDistFactorEngineer>(MultiWebDistFactorEngineer::BeamType::DeckedSlabBeam, pBroker, statusGroupID);
}

std::unique_ptr<PsLossEngineerBase> DeckedSlabBeamFactory::CreatePsLossEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const CGirderKey& girderKey) const
{
   GET_IFACE2(pBroker, ILossParameters, pLossParams);
   if ( pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP )
   {
      return std::make_unique<TimeStepLossEngineer>(pBroker,statusGroupID);
   }
   else
   {
      return std::make_unique<PsBeamLossEngineer>(PsBeamLossEngineer::BeamType::SingleT,pBroker,statusGroupID);
   }
}

std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> DeckedSlabBeamFactory::CreateHarpedStrandMover(const BeamFactory::Dimensions& dimensions, Float64 Hg) const
{
   Float64 A,B,C,F,W,Tt,Tb,J,EndBlockLength;
   GetDimensions(dimensions,A,B,C,F,W,Tt,Tb,J,EndBlockLength);
   const Float64 Xweb = (A - 2 * B - W) / 2;
   return CreateVerticalWebMover({ -Xweb, Xweb }, W, Hg < 0.0 ? C + Tt : Hg);
}

const std::vector<std::_tstring>& DeckedSlabBeamFactory::GetDimensionNames() const
{
   return m_DimNames;
}

const std::vector<Float64>& DeckedSlabBeamFactory::GetDefaultDimensions() const
{
   return m_DefaultDims;
}

const std::vector<const WBFL::Units::Length*>& DeckedSlabBeamFactory::GetDimensionUnits(bool bSIUnits) const
{
   return m_DimUnits[ bSIUnits ? 0 : 1 ];
}

void DeckedSlabBeamFactory::ValidateDimensions(const BeamFactory::Dimensions& dimensions,bool bSI,WBFL::System::ValidationReport& report) const
{
   Float64 A,B,C,F,W,Tt,Tb,J,EndBlockLength;
   GetDimensions(dimensions,A,B,C,F,W,Tt,Tb,J,EndBlockLength);

   if ( B <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("B must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("W must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( A < 2*(B+W) )
   {
      std::_tostringstream os;
      os << _T("A must be greater or equal to 2*(B+W)");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( C <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("C must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( Tt <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("Tt must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( C < Tb )
   {
      std::_tostringstream os;
      os << _T("C must be a greater or equal to Tb");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F < 0.0 )
   {
      std::_tostringstream os;
      os << _T("F must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( J < 0.0 )
   {
      std::_tostringstream os;
      os << _T("Maximum joint size must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
}

void DeckedSlabBeamFactory::SaveSectionDimensions(WBFL::System::IStructuredSave* pSave,const BeamFactory::Dimensions& dimensions) const
{
   pSave->BeginUnit(_T("DeckedSlabBeamDimensions"),2.0);
   for(const auto& name : m_DimNames)
   {
      Float64 value = GetDimension(dimensions,name);
      pSave->Property(name.c_str(),value);
   }
   pSave->EndUnit();
}

BeamFactory::Dimensions DeckedSlabBeamFactory::LoadSectionDimensions(WBFL::System::IStructuredLoad* pLoad) const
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
      if (pLoad->BeginUnit(_T("DeckedSlabBeamDimensions")))
      {
         dimVersion = pLoad->GetVersion();
      }
      else
      {
         THROW_LOAD(InvalidFileFormat, pLoad);
      }
   }

   for ( const auto& name : m_DimNames)
   {
      Float64 value;
      if (!pLoad->Property(name.c_str(), &value))
      {
         THROW_LOAD(InvalidFileFormat, pLoad);
      }

      dimensions.emplace_back(name,value);
   }

   if (14 <= parent_version && !pLoad->EndUnit())
   {
      THROW_LOAD(InvalidFileFormat, pLoad);
   }

   return dimensions;
}

bool DeckedSlabBeamFactory::IsPrismatic(const BeamFactory::Dimensions& dimensions) const
{
   Float64 endBlockLength = GetDimension(dimensions,_T("EndBlockLength"));
   return IsZero(endBlockLength) ? true : false;
}

bool DeckedSlabBeamFactory::IsPrismatic(const CSegmentKey& segmentKey) const
{
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData*  pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   return IsPrismatic(dimensions);
}

bool DeckedSlabBeamFactory::IsSymmetric(const CSegmentKey& segmentKey) const
{
   return true;
}

std::_tstring DeckedSlabBeamFactory::GetImage() const
{
   return std::_tstring(_T("DeckedSlabBeam.gif"));
}

std::_tstring DeckedSlabBeamFactory::GetSlabDimensionsImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeOverlay:
      strImage = _T("DeckedSlabBeam_Composite.gif");
      break;

   case pgsTypes::sdtNonstructuralOverlay:
      strImage = _T("DeckedSlabBeam_NSoverlay.gif");
      break;

   case pgsTypes::sdtNone:
      strImage = _T("DeckedSlabBeam_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring DeckedSlabBeamFactory::GetPositiveMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("+Mn_DeckedSlabBeam_Composite.gif");
      break;

   case pgsTypes::sdtNonstructuralOverlay:
   case pgsTypes::sdtNone:
      strImage =  _T("+Mn_DeckedSlabBeam_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring DeckedSlabBeamFactory::GetNegativeMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("-Mn_DeckedSlabBeam_Composite.gif");
      break;

   case pgsTypes::sdtNonstructuralOverlay:
   case pgsTypes::sdtNone:
      strImage =  _T("-Mn_DeckedSlabBeam_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring DeckedSlabBeamFactory::GetShearDimensionsSchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeOverlay:
      strImage =  _T("Vn_DeckedSlabBeam_Composite.gif");
      break;

   case pgsTypes::sdtNonstructuralOverlay:
   case pgsTypes::sdtNone:
      strImage =  _T("Vn_DeckedSlabBeam_Noncomposite.gif");
      break;

   default:
      ATLASSERT(false); // shouldn't get here
      break;
   };

   return strImage;
}

std::_tstring DeckedSlabBeamFactory::GetInteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();
   if ( section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth || 
      WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition() )
   {
      return _T("DeckedSlabBeam_Effective_Flange_Width_Interior_Girder_2008.gif");
   }
   else
   {
      return _T("DeckedSlabBeam_Effective_Flange_Width_Interior_Girder.gif");
   }
}

std::_tstring DeckedSlabBeamFactory::GetExteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();
   if ( section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth || 
      WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition() )
   {
      return _T("DeckedSlabBeam_Effective_Flange_Width_Exterior_Girder_2008.gif");
   }
   else
   {
      return _T("DeckedSlabBeam_Effective_Flange_Width_Exterior_Girder.gif");
   }
}

CLSID DeckedSlabBeamFactory::GetCLSID() const
{
   return CLSID_DeckedSlabBeamFactory;
}

CLSID DeckedSlabBeamFactory::GetFamilyCLSID() const
{
   return CLSID_DeckedSlabBeamFamily;
}

std::_tstring DeckedSlabBeamFactory::GetPublisher() const
{
   return std::_tstring(_T("WSDOT"));
}

std::_tstring DeckedSlabBeamFactory::GetPublisherContactInformation() const
{
   return std::_tstring(_T("http://www.wsdot.wa.gov/eesc/bridge"));
}

HINSTANCE DeckedSlabBeamFactory::GetResourceInstance() const
{
   return _Module.GetResourceInstance();
}

LPCTSTR DeckedSlabBeamFactory::GetImageResourceName() const
{
   return _T("DECKEDSLABBEAM");
}

HICON  DeckedSlabBeamFactory::GetIcon()  const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   return ::LoadIcon(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDI_DECKEDSLAB) );
}

void DeckedSlabBeamFactory::GetDimensions(const BeamFactory::Dimensions& dimensions,
                      Float64& A,Float64& B,Float64& C,Float64& F,Float64& W,Float64& Tt,Float64& Tb,Float64& Jmax,Float64& EndBlockLength) const
{
   A = GetDimension(dimensions,_T("A"));
   B = GetDimension(dimensions,_T("B"));
   C = GetDimension(dimensions,_T("C"));
   W = GetDimension(dimensions,_T("W"));
   Tt = GetDimension(dimensions,_T("Tt"));
   Tb = GetDimension(dimensions,_T("Tb"));
   F  = GetDimension(dimensions,_T("F"));
   Jmax = GetDimension(dimensions,_T("Jmax"));
   EndBlockLength = GetDimension(dimensions,_T("EndBlockLength"));
}

Float64 DeckedSlabBeamFactory::GetDimension(const BeamFactory::Dimensions& dimensions, const std::_tstring& name) const
{
   for (const auto& dim : dimensions)
   {
      if (name == dim.first)
      {
         return dim.second;
      }
   }

   ATLASSERT(false); // should never get here
   return -99999;
}

pgsTypes::SupportedDeckTypes DeckedSlabBeamFactory::GetSupportedDeckTypes(pgsTypes::SupportedBeamSpacing sbs) const
{
   pgsTypes::SupportedDeckTypes sdt;
   switch(sbs)
   {
   case pgsTypes::sbsUniformAdjacent:
   case pgsTypes::sbsGeneralAdjacent:
      sdt.push_back(pgsTypes::sdtCompositeOverlay);
      sdt.push_back(pgsTypes::sdtNonstructuralOverlay);
      sdt.push_back(pgsTypes::sdtNone);
      break;

   default:
      ATLASSERT(false);
   }
   return sdt;
}

pgsTypes::SupportedBeamSpacings DeckedSlabBeamFactory::GetSupportedBeamSpacings() const
{
   pgsTypes::SupportedBeamSpacings sbs;
   sbs.push_back(pgsTypes::sbsUniformAdjacent);
   sbs.push_back(pgsTypes::sbsGeneralAdjacent);

   return sbs;
}

bool DeckedSlabBeamFactory::IsSupportedBeamSpacing(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::SupportedBeamSpacings sbs = GetSupportedBeamSpacings();
   auto found = std::find(sbs.cbegin(), sbs.cend(), spacingType);
   return found == sbs.end() ? false : true;
}

std::optional<BeamSpacing> DeckedSlabBeamFactory::ConvertBeamSpacing(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType, Float64 spacing) const
{
   return std::nullopt;
}

pgsTypes::WorkPointLocations DeckedSlabBeamFactory::GetSupportedWorkPointLocations(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::WorkPointLocations wpls;
   wpls.push_back(pgsTypes::wplTopGirder);
//   wpls.push_back(pgsTypes::wplBottomGirder);

   return wpls;
}

bool DeckedSlabBeamFactory::IsSupportedWorkPointLocation(pgsTypes::SupportedBeamSpacing spacingType, pgsTypes::WorkPointLocation wpType) const
{
   pgsTypes::WorkPointLocations sbs = GetSupportedWorkPointLocations(spacingType);
   auto found = std::find(sbs.cbegin(), sbs.cend(),wpType);
   return found == sbs.end() ? false : true;
}

std::vector<pgsTypes::GirderOrientationType> DeckedSlabBeamFactory::GetSupportedGirderOrientation() const
{
   std::vector<pgsTypes::GirderOrientationType> types{ pgsTypes::Plumb,pgsTypes::StartNormal,pgsTypes::MidspanNormal,pgsTypes::EndNormal,pgsTypes::Balanced };
   return types;
}

bool DeckedSlabBeamFactory::IsSupportedGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return true;
}

pgsTypes::GirderOrientationType DeckedSlabBeamFactory::ConvertGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return orientation;
}

pgsTypes::SupportedDiaphragmTypes DeckedSlabBeamFactory::GetSupportedDiaphragms() const
{
   // only supports adjacent spacing so there can only be precast diaphragms
   pgsTypes::SupportedDiaphragmTypes diaphragmTypes;
   diaphragmTypes.push_back(pgsTypes::dtPrecast);
   return diaphragmTypes;
}

pgsTypes::SupportedDiaphragmLocationTypes DeckedSlabBeamFactory::GetSupportedDiaphragmLocations(pgsTypes::DiaphragmType type) const
{
   pgsTypes::SupportedDiaphragmLocationTypes locations;
   switch(type)
   {
   case pgsTypes::dtPrecast :
      locations.push_back(pgsTypes::dltInternal);
      break;

   case pgsTypes::dtCastInPlace :
      locations.push_back(pgsTypes::dltExternal);
      break;

   default:
      ATLASSERT(false);
   }

   return locations;
}

void DeckedSlabBeamFactory::GetAllowableSpacingRange(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedDeckType sdt, pgsTypes::SupportedBeamSpacing sbs, Float64* minSpacing, Float64* maxSpacing) const
{
   // we only allow adjacent spacing for this girder type so allowable spacing range is the joint spacing
   *minSpacing = 0.0;
   *maxSpacing = 0.0;

   Float64 J  = GetDimension(dimensions,_T("Jmax"));

   if ( sdt == pgsTypes::sdtCompositeOverlay || sdt == pgsTypes::sdtNone || sdt == pgsTypes::sdtCompositeOverlay || sdt == pgsTypes::sdtNonstructuralOverlay )
   {
      if(sbs == pgsTypes::sbsUniformAdjacent || sbs == pgsTypes::sbsGeneralAdjacent)
      {
         *minSpacing = 0;
         *maxSpacing = J;
      }
      else
      {
         ATLASSERT(false); // shouldn't get here
      }
   }
   else
   {
      ATLASSERT(false); // shouldn't get here
   }
}

WebIndexType DeckedSlabBeamFactory::GetWebCount(const BeamFactory::Dimensions& dimensions) const
{
   return 2;
}

Float64 DeckedSlabBeamFactory::GetBeamHeight(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("C")) + GetDimension(dimensions,_T("Tt"));
}

Float64 DeckedSlabBeamFactory::GetBeamWidth(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("A"));
}

void DeckedSlabBeamFactory::GetBeamTopWidth(const BeamFactory::Dimensions& dimensions, pgsTypes::MemberEndType endType, Float64* pLeftWidth, Float64* pRightWidth) const
{
   Float64 A = GetDimension(dimensions, _T("A"));
   Float64 F = GetDimension(dimensions, _T("F"));

   Float64 top = A - 2 * F;
   top /= 2.0;

   *pLeftWidth = top;
   *pRightWidth = top;
}

bool DeckedSlabBeamFactory::IsShearKey(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType) const
{
   return false;
}

void DeckedSlabBeamFactory::GetShearKeyAreas(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const
{
   *uniformArea = 0.0;
   *areaPerJoint = 0.0;
}

bool DeckedSlabBeamFactory::HasLongitudinalJoints() const
{
   return false;
}

bool DeckedSlabBeamFactory::IsLongitudinalJointStructural(pgsTypes::SupportedDeckType deckType,pgsTypes::AdjacentTransverseConnectivity connectivity) const
{
   return false;
}

bool DeckedSlabBeamFactory::HasTopFlangeThickening() const
{
   return false;
}

bool DeckedSlabBeamFactory::CanPrecamber() const
{
   return false;
}

GirderIndexType DeckedSlabBeamFactory::GetMinimumBeamCount() const
{
   return 1;
}

