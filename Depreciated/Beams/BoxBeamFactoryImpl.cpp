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

// These functions made the COM girder sections, segments and strand movers. The native functions of the factory replace them.
// This file isn't compiled.

void BoxBeamFactoryImpl::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker, StatusItemIDType statusID, const BeamFactory::Dimensions& dimensions, Float64 overallHeight, Float64 bottomFlangeHeight, IGirderSection** ppSection) const
{
   CComPtr<IBoxBeamSection> gdrSection;
   gdrSection.CoCreateInstance(CLSID_BoxBeamSection);
   CComPtr<IBoxBeam> beam;
   gdrSection->get_Beam(&beam);

   DimensionBeam(dimensions, beam);

   gdrSection.QueryInterface(ppSection);
}

void BoxBeamFactoryImpl::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusItemIDType statusID,const CSegmentKey& segmentKey,ISuperstructureMemberSegment** ppSegment) const
{
   CComPtr<IBoxBeamEndBlockSegment> segment;
   HRESULT hr = segment.CoCreateInstance(CLSID_BoxBeamEndBlockSegment);

   // Build up the beam shape
   GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);

   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   const GirderLibraryEntry* pGdrEntry = pGirder->GetGirderLibraryEntry();

   const GirderLibraryEntry::Dimensions& dimensions = pGdrEntry->GetDimensions();

   Float64 endBlockLength = GetDimension(dimensions,_T("EndBlockLength"));
   segment->put_EndBlockLength(etStart,endBlockLength);
   segment->put_EndBlockLength(etEnd,endBlockLength);

   CComPtr<IGirderSection> gdrSection;
   CreateGirderSection(pBroker,statusID,dimensions,-1,-1,&gdrSection);

   CComQIPtr<IBoxBeamSection> section(gdrSection);
   CComPtr<IBoxBeam> beam;
   section->get_Beam(&beam);

   ConfigureGirderShape(pGirder->GetSegment(segmentKey.segmentIndex), dimensions, beam);

   // Beam materials
   GET_IFACE2(pBroker,IIntervals,pIntervals);
   GET_IFACE2(pBroker,IMaterials,pMaterial);
   CComPtr<IMaterial> material;
   material.CoCreateInstance(CLSID_Material);

   IntervalIndexType nIntervals = pIntervals->GetIntervalCount();
   for ( IntervalIndexType intervalIdx = 0; intervalIdx < nIntervals; intervalIdx++ )
   {
      Float64 E = pMaterial->GetSegmentEc(segmentKey,intervalIdx);
      Float64 D = pMaterial->GetSegmentWeightDensity(segmentKey,intervalIdx);

      material->put_E(intervalIdx,E);
      material->put_Density(intervalIdx,D);
   }

   CComQIPtr<IShape> shape(section);

   segment->AddShape(shape,material,nullptr);

   CComQIPtr<ISuperstructureMemberSegment> ssmbrSegment(segment);
   ssmbrSegment.CopyTo(ppSegment);
}

void BoxBeamFactoryImpl::ConfigureSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, StatusItemIDType statusID, const CSegmentKey& segmentKey, ISuperstructureMemberSegment* pSSMbrSegment) const
{
   // do nothing... all the configuration was done in CreateSegment
}

void BoxBeamFactoryImpl::CreateSegmentShape(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs, pgsTypes::SectionBias sectionBias,IShape** ppShape) const
{
   // also, no need to create girder section, can just create the shape
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();

   CComPtr<IBoxBeam> beam;
   beam.CoCreateInstance(CLSID_BoxBeam);
   ConfigureGirderShape(pSegment, dimensions, beam);

   Float64 endBlockLength = GetDimension(dimensions, _T("EndBlockLength"));
   GET_IFACE2(pBroker,IBridge, pBridge);
   Float64 Lg = pBridge->GetSegmentLength(pSegment->GetSegmentKey());
   if (IsInEndBlock(Xs,sectionBias,endBlockLength,Lg))
   {
      // Xs is in the end block region
      beam->put_VoidCount(0);
   }


   beam.QueryInterface(ppShape);
}

void BoxBeamFactoryImpl::DimensionBeam(const BeamFactory::Dimensions& dimensions, IBoxBeam* pBeam) const
{
   // Hook point is at bottom center of bounding box.
   // Adjust hook point so top center of bounding box is at (0,0)
   Float64 Hg;
   pBeam->get_Height(&Hg);

   CComPtr<IPoint2d> hookPt;
   pBeam->get_HookPoint(&hookPt);
   hookPt->Offset(0, -Hg);
}

void BoxBeamFactoryImpl::ConfigureGirderShape(const CPrecastSegmentData* pSegment,const BeamFactory::Dimensions& dimensions, IBoxBeam* pBeam) const
{
   DimensionBeam(dimensions, pBeam);

   const CSegmentKey& segmentKey(pSegment->GetSegmentKey());
   if (segmentKey.girderIndex == 0 && ExcludeExteriorBeamShearKeys(dimensions))
   {
      pBeam->put_LeftBlockOut(VARIANT_FALSE);
   }

   const CGirderGroupData* pGroup = pSegment->GetGirder()->GetGirderGroup();
   if (segmentKey.girderIndex == pGroup->GetGirderCount() - 1 && ExcludeExteriorBeamShearKeys(dimensions))
   {
      pBeam->put_RightBlockOut(VARIANT_FALSE);
   }
}
