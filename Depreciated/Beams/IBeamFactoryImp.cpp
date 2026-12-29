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

void IBeamFactory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const BeamFactory::Dimensions& dimensions,Float64 overallHeight,Float64 bottomFlangeHeight,IGirderSection** ppSection) const
{
   CComPtr<IFlangedGirderSection2> gdrSection;
   gdrSection.CoCreateInstance(CLSID_FlangedGirderSection2);

   CComPtr<IPrecastBeam2> beam;
   gdrSection->get_Beam(&beam);

   DimensionAndPositionBeam(dimensions, beam);

   gdrSection.QueryInterface(ppSection);
}

void IBeamFactory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const CSegmentKey& segmentKey,ISuperstructureMemberSegment** ppSegment) const
{
   CComPtr<ISuperstructureMemberSegment> segment;

   GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   const CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);

   const GirderLibraryEntry* pGdrEntry = pGirder->GetGirderLibraryEntry();
   const GirderLibraryEntry::Dimensions& dimensions = pGdrEntry->GetDimensions();

   bool bPrismatic = IsPrismatic(segmentKey);
   if ( bPrismatic )
   {
      // prismatic
      segment.CoCreateInstance(CLSID_PrismaticSuperstructureMemberSegment);
   }
   else
   {
      // non-prismatic
      segment.CoCreateInstance(CLSID_FlangedGirderEndBlockSegment);
   }

   ATLASSERT(segment != nullptr);

   // Build up the beam shape
   Float64 ebWidth, ebLength, ebTransition;
   ebWidth      = GetDimension(dimensions,_T("EndBlockWidth"));
   ebLength     = GetDimension(dimensions,_T("EndBlockLength"));
   ebTransition = GetDimension(dimensions,_T("EndBlockTransition"));

   CComPtr<IGirderSection> gdrSection;
   CreateGirderSection(pBroker,statusGroupID,dimensions,-1,-1,&gdrSection);

   // Beam materials
   GET_IFACE2(pBroker,ILossParameters,pLossParams);
   CComPtr<IMaterial> material;
   if ( pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP )
   {
      CComPtr<IAgeAdjustedMaterial> aaMaterial;
      BuildAgeAdjustedGirderMaterialModel(pBroker,pSegment,segment,&aaMaterial);
      aaMaterial.QueryInterface(&material);
   }
   else
   {
      GET_IFACE2(pBroker,IIntervals,pIntervals);
      GET_IFACE2(pBroker,IMaterials,pMaterial);
      material.CoCreateInstance(CLSID_Material);

      IntervalIndexType nIntervals = pIntervals->GetIntervalCount();
      for ( IntervalIndexType intervalIdx = 0; intervalIdx < nIntervals; intervalIdx++ )
      {
         Float64 E = pMaterial->GetSegmentEc(segmentKey,intervalIdx);
         Float64 D = pMaterial->GetSegmentWeightDensity(segmentKey,intervalIdx);

         material->put_E(intervalIdx,E);
         material->put_Density(intervalIdx,D);
      }
   }


   if ( bPrismatic )
   {
      CComQIPtr<IPrismaticSuperstructureMemberSegment> prisSegment(segment);
      ATLASSERT(prisSegment);

      CComQIPtr<IShape> shape(gdrSection);
      ATLASSERT(shape);

      prisSegment->AddShape(shape,material,nullptr);
   }
   else
   {
      CComQIPtr<IFlangedGirderEndBlockSegment> ebSegment(segment);

      // define end blocks at both ends
      ebSegment->put_EndBlockLength(etStart,ebLength);
      ebSegment->put_EndBlockTransitionLength(etStart,ebTransition);
      ebSegment->put_EndBlockWidth(etStart,ebWidth);

      ebSegment->put_EndBlockLength(etEnd,ebLength);
      ebSegment->put_EndBlockTransitionLength(etEnd,ebTransition);
      ebSegment->put_EndBlockWidth(etEnd,ebWidth);

      CComQIPtr<IShape> shape(gdrSection);
      ATLASSERT(shape);

      ebSegment->AddShape(shape,material,nullptr);
   }

   segment.CopyTo(ppSegment);
}

void IBeamFactory::CreateSegmentShape(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs, pgsTypes::SectionBias sectionBias, IShape** ppShape) const
{
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   
   CComPtr<IPrecastBeam2> beam;
   beam.CoCreateInstance(CLSID_PrecastBeam2);

   DimensionAndPositionBeam(dimensions, beam);

   // Adjust width of section for end blocks
   GET_IFACE2(pBroker, IBridge, pBridge);
   Float64 Ls = pBridge->GetSegmentLength(pSegment->GetSegmentKey());

   Float64 w = GetDimension(dimensions, _T("EndBlockWidth"));
   Float64 l = GetDimension(dimensions, _T("EndBlockLength"));
   Float64 lt = GetDimension(dimensions, _T("EndBlockTransition"));

   std::array<Float64, 2> ebWidth{ w,w };
   std::array<Float64, 2> ebLength{ l,l };
   std::array<Float64, 2> ebTransition{ lt,lt };

   Float64 Wb, Wt;
   ::GetEndBlockWidth(Xs, Ls, (SectionBias)sectionBias, beam, ebWidth, ebLength, ebTransition, &Wt, &Wb);
   ::AdjustForEndBlocks(beam, Wt, Wb);

   beam.QueryInterface(ppShape);
}

void IBeamFactory::ConfigureSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, StatusItemIDType statusID, const CSegmentKey& segmentKey, ISuperstructureMemberSegment* pSSMbrSegment) const
{
   // do nothing... all the configuration was done in CreateSegment
}

void IBeamFactory::CreateStrandMover(const BeamFactory::Dimensions& dimensions,  Float64 Hg,
                                  BeamFactory::BeamFace endTopFace, Float64 endTopLimit, BeamFactory::BeamFace endBottomFace, Float64 endBottomLimit, 
                                  BeamFactory::BeamFace hpTopFace, Float64 hpTopLimit, BeamFactory::BeamFace hpBottomFace, Float64 hpBottomLimit, 
                                  Float64 endIncrement, Float64 hpIncrement, IStrandMover** strandMover) const
{
   HRESULT hr = S_OK;

   CComObject<CStrandMoverImpl>* pStrandMover;
   CComObject<CStrandMoverImpl>::CreateInstance(&pStrandMover);

   CComPtr<IStrandMover> sm = pStrandMover;

   // set the shape for harped strand bounds - only in the thinnest part of the web
   CComPtr<IRectangle> harp_rect;
   hr = harp_rect.CoCreateInstance(CLSID_Rect);
   ATLASSERT (SUCCEEDED(hr));

   Float64 c1;
   Float64 d1,d2,d3,d4,d5,d6,h;
   Float64 w1,w2,w3,w4,w5;
   Float64 t1,t2;
   Float64 ebWidth,ebLength,ebTransition;
   GetDimensions(dimensions,d1,d2,d3,d4,d5,d6,h,w1,w2,w3,w4,w5,t1,t2,c1,ebWidth,ebLength,ebTransition);

   Float64 width = Min(t1,t2);
   Float64 depth = (Hg < 0 ? h : Hg);

   harp_rect->put_Width(width);
   harp_rect->put_Height(depth);

   // hook point is in the middle of the rectangle
   // we need to position the rectangle such that (0,0) is at the top center
   // move the hook point to (0,-depth/2)
   CComPtr<IPoint2d> hook;
   hook.CoCreateInstance(CLSID_Point2d);
   hook->Move(0, -depth/2.0);

   harp_rect->putref_HookPoint(hook);

   CComPtr<IShape> shape;
   harp_rect->get_Shape(&shape);

   CComQIPtr<IConfigureStrandMover> configurer(sm);
   hr = configurer->AddRegion(shape, 0.0);
   ATLASSERT (SUCCEEDED(hr));

   // set vertical offset bounds and increments
   Float64 hptb  = hpTopFace     == BeamFactory::BeamFace::Bottom ? hpTopLimit     - depth : -hpTopLimit;
   Float64 hpbb  = hpBottomFace  == BeamFactory::BeamFace::Bottom ? hpBottomLimit  - depth : -hpBottomLimit;
   Float64 endtb = endTopFace    == BeamFactory::BeamFace::Bottom ? endTopLimit    - depth : -endTopLimit;
   Float64 endbb = endBottomFace == BeamFactory::BeamFace::Bottom ? endBottomLimit - depth : -endBottomLimit;

   hr = configurer->SetHarpedStrandOffsetBounds(0, depth, endtb, endbb, hptb, hpbb, hptb, hpbb, endtb, endbb, endIncrement, hpIncrement);

   ATLASSERT (SUCCEEDED(hr));

   hr = sm.CopyTo(strandMover);
   ATLASSERT (SUCCEEDED(hr));
}

void IBeamFactory::DimensionAndPositionBeam(const BeamFactory::Dimensions& dimensions, IPrecastBeam2* pBeam) const
{
   Float64 c1;
   Float64 d1, d2, d3, d4, d5, d6, h;
   Float64 w1, w2, w3, w4, w5;
   Float64 t1, t2;
   Float64 ebWidth, ebLength, ebTransition;
   GetDimensions(dimensions, d1, d2, d3, d4, d5, d6, h, w1, w2, w3, w4, w5, t1, t2, c1, ebWidth, ebLength, ebTransition);
   pBeam->put_W1(w1);
   pBeam->put_W2(w2);
   pBeam->put_W3(w3);
   pBeam->put_W4(w4);
   pBeam->put_W5(w5);
   pBeam->put_D1(d1);
   pBeam->put_D2(d2);
   pBeam->put_D3(d3);
   pBeam->put_D4(d4);
   pBeam->put_D5(d5);
   pBeam->put_D6(d6);
   pBeam->put_H(h);
   pBeam->put_T1(t1);
   pBeam->put_T2(t2);
   pBeam->put_C1(c1);

   // Hook point is at bottom center of bounding box.
   // Adjust hook point so top center of bounding box is at (0,0)
   CComPtr<IPoint2d> hookPt;
   pBeam->get_HookPoint(&hookPt);
   hookPt->Offset(0, -h);
}
