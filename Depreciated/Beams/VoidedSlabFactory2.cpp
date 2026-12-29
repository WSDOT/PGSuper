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

void VoidedSlab2Factory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const BeamFactory::Dimensions& dimensions,Float64 overallHeight,Float64 bottomFlangeHeight,IGirderSection** ppSection) const
{
   CComPtr<IVoidedSlabSection2> gdrSection;
   gdrSection.CoCreateInstance(CLSID_VoidedSlabSection2);
   CComPtr<IVoidedSlab2> beam;
   gdrSection->get_Beam(&beam);

   DimensionAndPositionBeam(dimensions, beam);

   gdrSection.QueryInterface(ppSection);
}

void VoidedSlab2Factory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusGroupIDType statusGroupID,const CSegmentKey& segmentKey,ISuperstructureMemberSegment** ppSegment) const
{
   CComPtr<IVoidedSlabEndBlockSegment> segment;
   segment.CoCreateInstance(CLSID_VoidedSlabEndBlockSegment);

   // Build up the beam shape
   GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData*  pGirder     = pGroup->GetGirder(segmentKey.girderIndex);
   const CPrecastSegmentData* pSegment    = pGirder->GetSegment(segmentKey.segmentIndex);

   const GirderLibraryEntry* pGdrEntry = pGirder->GetGirderLibraryEntry();
   const GirderLibraryEntry::Dimensions& dimensions = pGdrEntry->GetDimensions();

   CComPtr<IGirderSection> gdrSection;
   CreateGirderSection(pBroker,statusGroupID,dimensions,-1,-1,&gdrSection);
   CComQIPtr<IVoidedSlabSection2> section(gdrSection);

   // if this is an exterior girder, remove the shear key block outs
   CComPtr<IVoidedSlab2> voidedSlabShape;
   section->get_Beam(&voidedSlabShape);
   if ( segmentKey.girderIndex == 0 )
   {
      voidedSlabShape->put_LeftBlockOut(VARIANT_FALSE);
   }

   if ( segmentKey.girderIndex == pGroup->GetGirderCount()-1 )
   {
      voidedSlabShape->put_RightBlockOut(VARIANT_FALSE);
   }

   IndexType nVoids;
   voidedSlabShape->get_VoidCount(&nVoids);
   if (0 < nVoids)
   {
      // only model end blocks if there are voids
      Float64 endBlockLength = GetDimension(dimensions, _T("EndBlockLength"));
      segment->put_EndBlockLength(etStart, endBlockLength);
      segment->put_EndBlockLength(etEnd, endBlockLength);
   }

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

   CComQIPtr<IShape> shape(section);
   ATLASSERT(shape);
   segment->AddShape(shape,material,nullptr);

   CComQIPtr<ISuperstructureMemberSegment> ssmbrSegment(segment);
   ssmbrSegment.CopyTo(ppSegment);
}

void VoidedSlab2Factory::ConfigureSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, StatusItemIDType statusID, const CSegmentKey& segmentKey, ISuperstructureMemberSegment* pSSMbrSegment) const
{
   // do nothing... all the configuration was done in CreateSegment
}

void VoidedSlab2Factory::CreateSegmentShape(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs, pgsTypes::SectionBias sectionBias, IShape** ppShape) const
{
   CComPtr<IVoidedSlab2> beam;
   beam.CoCreateInstance(CLSID_VoidedSlab2);

   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();

   DimensionAndPositionBeam(dimensions, beam);

   GET_IFACE2(pBroker, IBridge, pBridge);
   Float64 Lg = pBridge->GetSegmentLength(pSegment->GetSegmentKey());
   Float64 endBlockLength = GetDimension(dimensions, _T("EndBlockLength"));
   if (IsInEndBlock(Xs, sectionBias, endBlockLength, Lg))
   {
      beam->put_VoidCount(0);
   }

   beam.QueryInterface(ppShape);
}

void VoidedSlab2Factory::CreateStrandMover(const BeamFactory::Dimensions& dimensions,  Float64 Hg,
                                  BeamFactory::BeamFace endTopFace, Float64 endTopLimit, BeamFactory::BeamFace endBottomFace, Float64 endBottomLimit, 
                                  BeamFactory::BeamFace hpTopFace, Float64 hpTopLimit, BeamFactory::BeamFace hpBottomFace, Float64 hpBottomLimit, 
                                  Float64 endIncrement, Float64 hpIncrement, IStrandMover** strandMover) const
{
   HRESULT hr = S_OK;

   CComObject<CStrandMoverImpl>* pStrandMover;
   CComObject<CStrandMoverImpl>::CreateInstance(&pStrandMover);

   CComPtr<IStrandMover> sm = pStrandMover;

   CComQIPtr<IConfigureStrandMover> configurer(sm);

   // Set the shapes for harped strand bounds 
   // Voided slabs don't normally support harped strands, so the question
   Float64 H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,J,EndBlockLength;
   WebIndexType N;
   GetDimensions(dimensions,H,W,D1,D2,H1,H2,S1,S2,C1,C2,C3,N,J,EndBlockLength);

   Float64 width = W;
   Float64 depth = (Hg < 0 ? H : Hg);

   if (N==0)
   {
      // easy part, no voids
      Float64 hook_offset = 0.0;

      CComPtr<IShape> shape;
      MakeRectangle(width, depth, hook_offset, 0.00, &shape);

      hr = configurer->AddRegion(shape, 0.0);
      ATLASSERT (SUCCEEDED(hr));
   }
   else
   {
      // multiple voids, put rectangles between them
      IndexType nIntVoids, nExtVoids;
      if ( N == 0 )
      {
         nIntVoids = 0;
         nExtVoids = 0;
      }
      else if ( N == 1 )
      {
         nIntVoids = 0;
         nExtVoids = 1;
      }
      else
      {
         nExtVoids = 2;
         nIntVoids = N - nExtVoids;
      }

      Float64 t_ext;
      if ( nIntVoids == 0 )
      {
         t_ext = (width - (nExtVoids-1)*S1 - D1)/2;
      }
      else
      {
         t_ext = (width - (nIntVoids-1)*S2 - 2*S1 - D1)/2;
      }

      // thickness of interior "web" (between interior voids)
      Float64 t_int;
      if ( nIntVoids == 0 )
      {
         t_int = 0;
      }
      else
      {
         t_int = S2 - D2;
      }

      // thickness of "web" between interior and exterior voids)
      Float64 t_ext_int;
      if ( nIntVoids == 0 )
      {
         t_ext_int = S1 - D1;
      }
      else
      {
         t_ext_int = S1 - D1/2 - D2/2;
      }

      Float64 end_loc = (width-t_ext)/2.0; 

      // rectangles at ends
      CComPtr<IShape> shapel, shaper;
      MakeRectangle(t_ext, depth - C1 - C2, -end_loc, -(C1+C2), &shapel);
      MakeRectangle(t_ext, depth - C1 - C2,  end_loc, -(C1+C2), &shaper);

      hr = configurer->AddRegion(shapel, 0.0);
      ATLASSERT (SUCCEEDED(hr));
      
      hr = configurer->AddRegion(shaper, 0.0);
      ATLASSERT (SUCCEEDED(hr));

      if ( nIntVoids == 0 && nExtVoids == 2 )
      {
         CComPtr<IShape> shape;
         MakeRectangle(t_ext_int, depth, 0.00, 0.00, &shape);
         hr = configurer->AddRegion(shape, 0.0);
         ATLASSERT (SUCCEEDED(hr));
      }
      else if ( 0 < nIntVoids )
      {
         // rectangles between interior and exterior voids
         Float64 loc = width/2 - t_ext - D1 - t_ext_int/2;
         shapel.Release();
         shaper.Release();

         MakeRectangle(t_ext_int, depth, -loc, 0.00, &shapel);
         MakeRectangle(t_ext_int, depth,  loc, 0.00, &shaper);

         hr = configurer->AddRegion(shapel, 0.0);
         ATLASSERT (SUCCEEDED(hr));
         
         hr = configurer->AddRegion(shaper, 0.0);
         ATLASSERT (SUCCEEDED(hr));

         // rectangles between interior voids
         loc = width/2 - t_ext - D1 - t_ext_int - D2 - t_int/2;
         loc *= -1;
         for ( Uint16 i = 1; i < nIntVoids; i++ )
         {
            CComPtr<IShape> shape;
            MakeRectangle(t_int,depth,loc,0.00,&shape);
            hr = configurer->AddRegion(shape, 0.0);
            ATLASSERT (SUCCEEDED(hr));

            loc += S2;
         }
      }
   }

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

void VoidedSlab2Factory::DimensionAndPositionBeam(const BeamFactory::Dimensions& dimensions, IVoidedSlab2* pBeam) const
{
   Float64 H, W, D1, D2, H1, H2, S1, S2, C1, C2, C3, J, EndBlockLength;
   IndexType N;
   GetDimensions(dimensions, H, W, D1, D2, H1, H2, S1, S2, C1, C2, C3, N, J, EndBlockLength);

   pBeam->put_Height(H);
   pBeam->put_Width(W);
   pBeam->put_C1(C1);
   pBeam->put_C2(C2);
   pBeam->put_C3(C3);
   pBeam->put_ExteriorVoidDiameter(D1);
   pBeam->put_InteriorVoidDiameter(D2);
   pBeam->put_ExteriorVoidElevation(H1);
   pBeam->put_InteriorVoidElevation(H2);
   pBeam->put_ExteriorVoidSpacing(S1);
   pBeam->put_InteriorVoidSpacing(S2);
   pBeam->put_VoidCount(N);


   // Hook point is at bottom center of bounding box.
   // Adjust hook point so top center of bounding box is at (0,0)
   Float64 Hg;
   pBeam->get_Height(&Hg);

   CComPtr<IPoint2d> hookPt;
   pBeam->get_HookPoint(&hookPt);
   hookPt->Offset(0, -Hg);
}
