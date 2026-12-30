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

// VoidedSlab2Factory.cpp : Implementation of CVoidedSlab2Factory
#include "stdafx.h"
#include "Beams.h"
#include "resource.h"
#include <Plugins\Beams.h>
#include <Plugins\BeamFamilyCLSID.h>
#include "VoidedSlabFactory2.h"
#include <Beams/IBeamDistFactorEngineer.h>
#include <Beams/VoidedSlab2DistFactorEngineer.h>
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
#include <psgLib/GirderLibraryEntry.h>
#include <psgLib/SectionPropertiesCriteria.h>
#include <psgLib/SpecificationCriteria.h>
#include <System\XStructuredLoad.h>

#include <GenericBridgeModel/GenericBridgeModel.h>
#include <Beams/SegmentFactory.h>
#include <Beams/HarpedStrandMoverFactory.h>

using namespace PGS::Beams;

INIT_BEAM_FACTORY_SINGLETON(VoidedSlab2Factory)

VoidedSlab2Factory::VoidedSlab2Factory() : BeamFactory()
{
   // Initialize with default values... This are not necessarily valid dimensions
   m_DimNames.emplace_back(_T("H"));
   m_DimNames.emplace_back(_T("W"));
   m_DimNames.emplace_back(_T("Number_of_Voids"));
   m_DimNames.emplace_back(_T("D1"));
   m_DimNames.emplace_back(_T("D2"));
   m_DimNames.emplace_back(_T("H1"));
   m_DimNames.emplace_back(_T("H2"));
   m_DimNames.emplace_back(_T("S1"));
   m_DimNames.emplace_back(_T("S2"));
   m_DimNames.emplace_back(_T("C1"));
   m_DimNames.emplace_back(_T("C2"));
   m_DimNames.emplace_back(_T("C3"));
   m_DimNames.emplace_back(_T("Jmax"));
   m_DimNames.emplace_back(_T("EndBlockLength"));

   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(18.0,WBFL::Units::Measure::Inch)); // H
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(48.0,WBFL::Units::Measure::Inch)); // W
   m_DefaultDims.emplace_back(3);                                           // Number of Voids
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(10.0,WBFL::Units::Measure::Inch)); // D1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(10.0,WBFL::Units::Measure::Inch)); // D2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.0,WBFL::Units::Measure::Inch)); // H1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.0,WBFL::Units::Measure::Inch)); // H2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.5,WBFL::Units::Measure::Inch)); // S1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(12.5,WBFL::Units::Measure::Inch)); // S2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // C1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // C2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 1.0,WBFL::Units::Measure::Inch)); // C3
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Inch));  // Max Joint Spacing
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(36.0,WBFL::Units::Measure::Inch)); // End Block Length

   // SI Units
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H 
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W
   m_DimUnits[0].emplace_back((const WBFL::Units::Length*)BFDIMUNITSCALAR);// Number of Voids
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // D1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // D2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // S1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // S2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C3
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Max joint size
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // End Block Length

   // US Units
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H 
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W
   m_DimUnits[1].emplace_back((const WBFL::Units::Length*)BFDIMUNITSCALAR);// Number of Voids
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // D1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // D2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // S1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // S2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C3
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Max joint size
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // End Block Length
}

void VoidedSlab2Factory::DimensionAndPositionBeam(const BeamFactory::Dimensions& dimensions, WBFL::Geometry::VoidedSlab2& beam) const
{
   Float64 H, W, D1, D2, H1, H2, S1, S2, C1, C2, C3, J, EndBlockLength;
   IndexType N;
   GetDimensions(dimensions, H, W, D1, D2, H1, H2, S1, S2, C1, C2, C3, N, J, EndBlockLength);

   beam.SetHeight(H);
   beam.SetWidth(W);
   beam.SetC1(C1);
   beam.SetC2(C2);
   beam.SetC3(C3);
   beam.SetExteriorVoidDiameter(D1);
   beam.SetInteriorVoidDiameter(D2);
   beam.SetExteriorVoidElevation(H1);
   beam.SetInteriorVoidElevation(H2);
   beam.SetExteriorVoidSpacing(S1);
   beam.SetInteriorVoidSpacing(S2);
   beam.SetVoidCount(N);


   beam.Offset(0, -beam.GetHeight()); // top center at (0,0)
}

std::unique_ptr<WBFL::GenericBridge::GirderSection> VoidedSlab2Factory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::Dimensions& dimensions, Float64 overallHeight, Float64 bottomFlangeDepth) const
{
   WBFL::Geometry::VoidedSlab2 beam;
   DimensionAndPositionBeam(dimensions, beam);

   return std::make_unique<WBFL::GenericBridge::VoidedSlabSection2>(beam);
}

std::unique_ptr<WBFL::GenericBridge::GirderSegment> VoidedSlab2Factory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description) const
{
   const auto& dimensions = GetGirderDimensions(description);
   const auto endBlockLength = 0.0 < GetDimension(dimensions, _T("Number_of_Voids")) ? GetDimension(dimensions, _T("EndBlockLength")) : 0.0; // only a slab with voids has end blocks
   const auto section = CreateGirderSection(pBroker, dimensions, -1, -1);
   auto beam = static_cast<const WBFL::GenericBridge::VoidedSlabSection2&>(*section).GetBeam();
   // the girders at the edges of the bridge don't have a shear key on the outside
   if (IsLeftExterior(description)) beam.SetLeftBlockout(false);
   if (IsRightExterior(description)) beam.SetRightBlockout(false);
   return std::make_unique<WBFL::GenericBridge::SolidEndBlockSegment>(GetSegmentLayout(description), WBFL::GenericBridge::VoidedSlabSection2(beam), description.Material, endBlockLength, endBlockLength);
}

Float64 VoidedSlab2Factory::GetSegmentHeight(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs) const
{
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   Float64 H = GetDimension(dimensions, _T("H"));
   return H;
}

void VoidedSlab2Factory::LayoutSectionChangePointsOfInterest(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,pgsPoiMgr* pPoiMgr) const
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

   IndexType nVoids = (IndexType)pGdrEntry->GetDimension(_T("Number_of_Voids"));

   Float64 endBlockLength = pGdrEntry->GetDimension(_T("EndBlockLength"));

   if ( 0 < nVoids && !IsZero(endBlockLength) )
   {
      pgsPointOfInterest poiLeftFace1(segmentKey, endBlockLength, POI_SECTCHANGE_LEFTFACE);
      pgsPointOfInterest poiRightFace1(segmentKey, endBlockLength, POI_SECTCHANGE_RIGHTFACE);
      PoiIDType poiID = pPoiMgr->AddPointOfInterest( poiLeftFace1 );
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

std::unique_ptr<DistFactorEngineer> VoidedSlab2Factory::CreateDistFactorEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const pgsTypes::SupportedBeamSpacing* pSpacingType,const pgsTypes::SupportedDeckType* pDeckType, const pgsTypes::AdjacentTransverseConnectivity* pConnect) const
{
   GET_IFACE2(pBroker, IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();

   // use passed value if not null
   pgsTypes::SupportedDeckType deckType = (pDeckType!=nullptr) ? *pDeckType : pDeck->GetDeckType();
   pgsTypes::SupportedBeamSpacing spacingType = (pSpacingType!=nullptr) ? *pSpacingType : pBridgeDesc->GetGirderSpacingType();
   
   if (spacingType==pgsTypes::sbsUniformAdjacent || spacingType==pgsTypes::sbsGeneralAdjacent || spacingType==pgsTypes::sbsConstantAdjacent)
   {
      return std::make_unique<VoidedSlab2DistFactorEngineer>(pBroker,statusGroupID);
   }
   else
   {
      // this is a type b section... type b's are the same as type c's which are U-beams
      ATLASSERT( deckType == pgsTypes::sdtCompositeCIP || deckType == pgsTypes::sdtCompositeSIP );

      return std::make_unique<UBeamDistFactorEngineer>(pBroker,statusGroupID, true, true);
   }
   ATLASSERT(false);
   return nullptr;
}

std::unique_ptr<PsLossEngineerBase> VoidedSlab2Factory::CreatePsLossEngineer(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const CGirderKey& girderKey) const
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

      IndexType nVoids = (IndexType)pGdrEntry->GetDimension(_T("Number_of_Voids"));

      return std::make_unique<PsBeamLossEngineer>(nVoids == 0 ? PsBeamLossEngineer::BeamType::SolidSlab : PsBeamLossEngineer::BeamType::SingleT,pBroker,statusGroupID);
   }
}

std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> VoidedSlab2Factory::CreateHarpedStrandMover(const BeamFactory::Dimensions& dimensions, Float64 Hg) const
{
   Float64 H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,J,EndBlockLength;
   WebIndexType N;
   GetDimensions(dimensions,H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,N,J,EndBlockLength);
   const Float64 depth = Hg < 0.0 ? H : Hg;
   if (N == 0) return CreateVerticalWebMover({ 0.0 }, W, depth);

   // the strands are beside the voids and between them
   auto mover = std::make_shared<WBFL::GenericBridge::HarpedStrandMover>();
   const IndexType nExteriorVoids = Min(N, WebIndexType(2));
   const IndexType nInteriorVoids = N - nExteriorVoids;
   const Float64 edge = nInteriorVoids == 0 ? (W - (nExteriorVoids - 1) * S1 - D1) / 2 : (W - (nInteriorVoids - 1) * S2 - 2 * S1 - D1) / 2;
   const Float64 Xedge = (W - edge) / 2;
   AddVerticalWeb(*mover, -Xedge, edge, depth - C1 - C2, C1 + C2);
   AddVerticalWeb(*mover, Xedge, edge, depth - C1 - C2, C1 + C2);
   if (nInteriorVoids == 0)
   {
      if (nExteriorVoids == 2) AddVerticalWeb(*mover, 0.0, S1 - D1, depth);
      return mover;
   }
   const Float64 gap = S1 - (D1 + D2) / 2; // between an exterior and an interior void
   const Float64 Xgap = W / 2 - edge - D1 - gap / 2;
   AddVerticalWeb(*mover, -Xgap, gap, depth);
   AddVerticalWeb(*mover, Xgap, gap, depth);
   const Float64 interiorGap = S2 - D2;
   for (IndexType i = 0; i + 1 < nInteriorVoids; i++) AddVerticalWeb(*mover, -Xgap + gap / 2 + D2 + interiorGap / 2 + i * S2, interiorGap, depth);
   return mover;
}

const std::vector<std::_tstring>& VoidedSlab2Factory::GetDimensionNames() const
{
   return m_DimNames;
}

const std::vector<Float64>& VoidedSlab2Factory::GetDefaultDimensions() const
{
   return m_DefaultDims;
}

const std::vector<const WBFL::Units::Length*>& VoidedSlab2Factory::GetDimensionUnits(bool bSIUnits) const
{
   return m_DimUnits[ bSIUnits ? 0 : 1 ];
}

void VoidedSlab2Factory::ValidateDimensions(const BeamFactory::Dimensions& dimensions,bool bSI,WBFL::System::ValidationReport& report) const
{
   Float64 H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,J,EndBlockLength;
   WebIndexType N;
   GetDimensions(dimensions,H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,N,J,EndBlockLength);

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

   if ( N < 0 )
   {
      std::_tostringstream os;
      os << _T("Invalid Number of Voids");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
   else if (N == 0)
   {
      if ( !IsZero(D1) || !IsZero(D2) )
      {
         std::_tostringstream os;
         os << _T("Void Diameter Must Be Zero If No Voids");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( !IsZero(S1) || !IsZero(S2) )
      {
         std::_tostringstream os;
         os << _T("Invalid - Void Spacing Must Be Zero If No Voids");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }
   }
   else // (N > 0)
   {
      if ( N == 1 && !IsZero(S1) )
      {
         std::_tostringstream os;
         os << _T("Invalid - Exterior Void Spacing Must Be Zero");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( (N == 1 || N == 2) && !IsZero(D2) )
      {
         std::_tostringstream os;
         os << _T("Invalid - Interior Void Diameter Must Be Zero");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( (N == 1 || N == 2) && !IsZero(S2) )
      {
         std::_tostringstream os;
         os << _T("Invalid - Interior Void Spacing Must Be Zero");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( D1 <= 0.0 )
      {
         std::_tostringstream os;
         os << _T("Exterior Void Diameter Must Be Greater Than Zero");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }

      if ( H <= D1 )
      {
         std::_tostringstream os;
         os << _T("Exterior Void Diameter must be less than slab height");
         report.AddError(_T("PGS.Beams.Dimensions"), os.str());
         return;
      }


      if ( 2 < N )
      {
         if ( D2 <= 0.0 )
         {
            std::_tostringstream os;
            os << _T("Interior Void Diameter Must Be Greater Than Zero");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }

         if ( H <= D2 )
         {
            std::_tostringstream os;
            os << _T("Interior Void Diameter must be less than slab height");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }
      }

      if ( N == 1 )
      {
         if ( W <= D1 )
         {
            std::_tostringstream os;
            os << _T("Void Diameter must be less than slab width");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }

         if ( W <= D1 )
         {
            std::_tostringstream os;
            os << _T("Void Diameter must be less than slab width");
            report.AddError(_T("PGS.Beams.Dimensions"), os.str());
            return;
         }
      }
      else
      {
         if ( N == 2 )
         {
            if ( W <= S1 + D1 )
            {
               std::_tostringstream os;
               os << _T("Slab must be wider than width occupied by voids");
               report.AddError(_T("PGS.Beams.Dimensions"), os.str());
               return;
            }

            if ( S1 <= D1 )
            {
               std::_tostringstream os;
               os << _T("Void spacing must be greater than void diameter");
               report.AddError(_T("PGS.Beams.Dimensions"), os.str());
               return;
            }
         }
         else
         {
            if ( W <= (N-3)*S2 + 2*S1 + D1 )
            {
               std::_tostringstream os;
               os << _T("Slab must be wider than width occupied by voids");
               report.AddError(_T("PGS.Beams.Dimensions"), os.str());
               return;
            }

            if ( S1 <= D1/2+D2/2 )
            {
               std::_tostringstream os;
               os << _T("Void spacing must be greater than void diameter");
               report.AddError(_T("PGS.Beams.Dimensions"), os.str());
               return;
            }

            if ( 3 < N && S2 <= D2 )
            {
               std::_tostringstream os;
               os << _T("Void spacing must be greater than void diameter");
               report.AddError(_T("PGS.Beams.Dimensions"), os.str());
               return;
            }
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

void VoidedSlab2Factory::SaveSectionDimensions(WBFL::System::IStructuredSave* pSave,const BeamFactory::Dimensions& dimensions) const
{
   pSave->BeginUnit(_T("VoidedSlab2Dimensions"),3.0);
   for(const auto& name : m_DimNames)
   {
      Float64 value = GetDimension(dimensions,name);
      pSave->Property(name.c_str(),value);
   }
   pSave->EndUnit();
}

BeamFactory::Dimensions VoidedSlab2Factory::LoadSectionDimensions(WBFL::System::IStructuredLoad* pLoad) const
{
   Float64 parent_version;
   if ( pLoad->GetParentUnit() == _T("GirderLibraryEntry") )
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
      if ( pLoad->BeginUnit(_T("VoidedSlab2Dimensions")) )
      {
         dimVersion = pLoad->GetVersion();
      }
      else
      {
         THROW_LOAD(InvalidFileFormat,pLoad);
      }
   }

   for(const auto& name : m_DimNames)
   {
      Float64 value = 0;
      if ( !pLoad->Property(name.c_str(),&value) )
      {
         if ( name == _T("C3") && dimVersion < 3)
         {
            // C3 was introduced in dimVersion 3
            // if version is less, it is ok to fail and continue
            value = 0;
         }
         else
         {
            THROW_LOAD(InvalidFileFormat,pLoad);
         }
      }

      dimensions.emplace_back(name,value);
   }

   if ( 14 <= parent_version && !pLoad->EndUnit() )
   {
      THROW_LOAD(InvalidFileFormat,pLoad);
   }

   return dimensions;
}

bool VoidedSlab2Factory::IsPrismatic(const BeamFactory::Dimensions& dimensions) const
{
   Float64 endBlockLength = GetDimension(dimensions,_T("EndBlockLength"));
   return IsZero(endBlockLength) ? true : false;
}

bool VoidedSlab2Factory::IsPrismatic(const CSegmentKey& segmentKey) const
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

bool VoidedSlab2Factory::IsSymmetric(const CSegmentKey& segmentKey) const
{
   return true;
}

std::_tstring VoidedSlab2Factory::GetImage() const
{
   return std::_tstring(_T("VoidedSlab2.jpg"));
}

std::_tstring VoidedSlab2Factory::GetSlabDimensionsImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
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

std::_tstring VoidedSlab2Factory::GetPositiveMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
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

std::_tstring VoidedSlab2Factory::GetNegativeMomentCapacitySchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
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

std::_tstring VoidedSlab2Factory::GetShearDimensionsSchematicImage(pgsTypes::SupportedDeckType deckType) const
{
   std::_tstring strImage;
   switch(deckType)
   {
   case pgsTypes::sdtCompositeCIP:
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

std::_tstring VoidedSlab2Factory::GetInteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();
   if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
      WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
   {
      return _T("VoidedSlab_Effective_Flange_Width_Interior_Girder_2008.gif");
   }
   else
   {
      return _T("VoidedSlab_Effective_Flange_Width_Interior_Girder.gif");
   }
}

std::_tstring VoidedSlab2Factory::GetExteriorGirderEffectiveFlangeWidthImage(std::shared_ptr<WBFL::EAF::Broker> pBroker,pgsTypes::SupportedDeckType deckType) const
{
   GET_IFACE2(pBroker, ILibrary,       pLib);
   GET_IFACE2(pBroker, ISpecification, pSpec);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( pSpec->GetSpecification().c_str() );
   const auto& specification_criteria = pSpecEntry->GetSpecificationCriteria();
   const auto& section_properties_criteria = pSpecEntry->GetSectionPropertiesCriteria();
   if (section_properties_criteria.EffectiveFlangeWidthMethod == pgsTypes::efwmTribWidth ||
      WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= specification_criteria.GetEdition())
   {
      return _T("VoidedSlab_Effective_Flange_Width_Exterior_Girder_2008.gif");
   }
   else
   {
      return _T("VoidedSlab_Effective_Flange_Width_Exterior_Girder.gif");
   }
}

CLSID VoidedSlab2Factory::GetCLSID() const
{
   return CLSID_VoidedSlab2Factory;
}

CLSID VoidedSlab2Factory::GetFamilyCLSID() const
{
   return CLSID_SlabBeamFamily;
}

std::_tstring VoidedSlab2Factory::GetPublisher() const
{
   return std::_tstring(_T("WSDOT"));
}

std::_tstring VoidedSlab2Factory::GetPublisherContactInformation() const
{
   return std::_tstring(_T("http://www.wsdot.wa.gov/eesc/bridge"));
}

HINSTANCE VoidedSlab2Factory::GetResourceInstance() const
{
   return _Module.GetResourceInstance();
}

LPCTSTR VoidedSlab2Factory::GetImageResourceName() const
{
   return _T("VOIDEDSLAB2");
}

HICON  VoidedSlab2Factory::GetIcon() const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   return ::LoadIcon(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDI_VOIDEDSLAB2) );
}

void VoidedSlab2Factory::GetDimensions(const BeamFactory::Dimensions& dimensions,
                      Float64& H,Float64& W,Float64& D1,Float64& D2,Float64& H1,Float64& H2,Float64& S1,Float64& S2,Float64& C1,Float64& C2,Float64& C3,WebIndexType& N,Float64& J,Float64& EndBlockLength) const
{
   H = GetDimension(dimensions,_T("H"));
   W = GetDimension(dimensions,_T("W"));
   D1 = GetDimension(dimensions,_T("D1"));
   D2 = GetDimension(dimensions,_T("D2"));
   H1 = GetDimension(dimensions,_T("H1"));
   H2 = GetDimension(dimensions,_T("H2"));
   S1 = GetDimension(dimensions,_T("S1"));
   S2 = GetDimension(dimensions,_T("S2"));
   C1 = GetDimension(dimensions,_T("C1"));
   C2 = GetDimension(dimensions,_T("C2"));
   C3 = GetDimension(dimensions,_T("C3"));
   N = (WebIndexType)GetDimension(dimensions,_T("Number_of_Voids"));
   J = GetDimension(dimensions,_T("Jmax"));
   EndBlockLength = GetDimension(dimensions,_T("EndBlockLength"));
}

Float64 VoidedSlab2Factory::GetDimension(const BeamFactory::Dimensions& dimensions, const std::_tstring& name) const
{
   for (const auto& dim : dimensions)
   {
      if ( name == dim.first )
      {
         return dim.second;
      }
   }

   ATLASSERT(false); // should never get here
   return -99999;
}

pgsTypes::SupportedDeckTypes VoidedSlab2Factory::GetSupportedDeckTypes(pgsTypes::SupportedBeamSpacing sbs) const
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

pgsTypes::SupportedBeamSpacings VoidedSlab2Factory::GetSupportedBeamSpacings() const
{
   pgsTypes::SupportedBeamSpacings sbs;
   sbs.push_back(pgsTypes::sbsUniformAdjacent);
   sbs.push_back(pgsTypes::sbsGeneralAdjacent);
   sbs.push_back(pgsTypes::sbsUniform);
   sbs.push_back(pgsTypes::sbsGeneral);

   return sbs;
}

bool VoidedSlab2Factory::IsSupportedBeamSpacing(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::SupportedBeamSpacings sbs = GetSupportedBeamSpacings();
   auto found = std::find(sbs.cbegin(), sbs.cend(), spacingType);
   return found == sbs.end() ? false : true;
}

std::optional<BeamSpacing> VoidedSlab2Factory::ConvertBeamSpacing(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedBeamSpacing spacingType, Float64 spacing) const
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

pgsTypes::WorkPointLocations VoidedSlab2Factory::GetSupportedWorkPointLocations(pgsTypes::SupportedBeamSpacing spacingType) const
{
   pgsTypes::WorkPointLocations wpls;
   wpls.push_back(pgsTypes::wplTopGirder);
   wpls.push_back(pgsTypes::wplBottomGirder);

   return wpls;
}

bool VoidedSlab2Factory::IsSupportedWorkPointLocation(pgsTypes::SupportedBeamSpacing spacingType, pgsTypes::WorkPointLocation wpType) const
{
   pgsTypes::WorkPointLocations sbs = GetSupportedWorkPointLocations(spacingType);
   auto found = std::find(sbs.cbegin(), sbs.cend(), wpType);
   return found == sbs.end() ? false : true;
}

std::vector<pgsTypes::GirderOrientationType> VoidedSlab2Factory::GetSupportedGirderOrientation() const
{
   std::vector<pgsTypes::GirderOrientationType> types{ pgsTypes::Plumb, pgsTypes::StartNormal,pgsTypes::MidspanNormal,pgsTypes::EndNormal,pgsTypes::Balanced };
   return types;
}

bool VoidedSlab2Factory::IsSupportedGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return true;
}

pgsTypes::GirderOrientationType VoidedSlab2Factory::ConvertGirderOrientation(pgsTypes::GirderOrientationType orientation) const
{
   return orientation;
}

pgsTypes::SupportedDiaphragmTypes VoidedSlab2Factory::GetSupportedDiaphragms() const
{
   pgsTypes::SupportedDiaphragmTypes diaphragmTypes;
   diaphragmTypes.push_back(pgsTypes::dtCastInPlace);
   return diaphragmTypes;
}

pgsTypes::SupportedDiaphragmLocationTypes VoidedSlab2Factory::GetSupportedDiaphragmLocations(pgsTypes::DiaphragmType type) const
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

void VoidedSlab2Factory::GetAllowableSpacingRange(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedDeckType sdt, pgsTypes::SupportedBeamSpacing sbs, Float64* minSpacing, Float64* maxSpacing) const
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

WebIndexType VoidedSlab2Factory::GetWebCount(const BeamFactory::Dimensions& dimensions) const
{
   WebIndexType nv = (WebIndexType)GetDimension(dimensions,_T("Number_of_Voids"));
   return nv+1;
}

Float64 VoidedSlab2Factory::GetBeamHeight(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("H"));
}

Float64 VoidedSlab2Factory::GetBeamWidth(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   return GetDimension(dimensions,_T("W"));
}

void VoidedSlab2Factory::GetBeamTopWidth(const BeamFactory::Dimensions& dimensions, pgsTypes::MemberEndType endType, Float64* pLeftWidth, Float64* pRightWidth) const
{
   Float64 W = GetDimension(dimensions,_T("W"));
   Float64 C1 = GetDimension(dimensions,_T("C1"));

   Float64 top = W - 2*C1;
   top /= 2.0;

   *pLeftWidth = top;
   *pRightWidth = top;
}

bool VoidedSlab2Factory::IsShearKey(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType) const
{
   return false;
}

void VoidedSlab2Factory::GetShearKeyAreas(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const
{
   *uniformArea = 0.0;
   *areaPerJoint = 0.0;
}

bool VoidedSlab2Factory::HasLongitudinalJoints() const
{
   return false;
}

bool VoidedSlab2Factory::IsLongitudinalJointStructural(pgsTypes::SupportedDeckType deckType,pgsTypes::AdjacentTransverseConnectivity connectivity) const
{
   return false;
}

bool VoidedSlab2Factory::HasTopFlangeThickening() const
{
   return false;
}

GirderIndexType VoidedSlab2Factory::GetMinimumBeamCount() const
{
   return 1;
}

bool VoidedSlab2Factory::CanPrecamber() const
{
   return false;
}

