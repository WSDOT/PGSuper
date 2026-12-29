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

void BulbTeeFactory::CreateGirderSection(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusItemIDType statusID,const BeamFactory::Dimensions& dimensions,Float64 overallHeight,Float64 bottomFlangeHeight,IGirderSection** ppSection) const
{
   m_StatusGroupID = statusID; // catch status group id here so we can use it later

   ATLASSERT(overallHeight < 0); // not a variable depth section
   ATLASSERT(bottomFlangeHeight < 0); // not a variable bottom flange section

   CComPtr<IBulbTeeSection> gdrSection;
   gdrSection.CoCreateInstance(CLSID_BulbTeeSection);
   CComPtr<IBulbTee2> beam;
   gdrSection->get_Beam(&beam);

   Float64 c1;
   Float64 d1,d2,d3,d4,d5,d6,d7;
   Float64 w1,w2,w3,w4,wmin,wmax;
   Float64 t1,t2;
   GetDimensions(dimensions,c1,d1,d2,d3,d4,d5,d6,d7,w1,w2,w3,w4,wmin,wmax,t1,t2);
   beam->put_W1(w1);
   beam->put_W2(w2);
   beam->put_W3(w3);
   beam->put_W4(w4);

   if ( pBroker == nullptr )
   {
      beam->put_W5(wmax / 2);
      beam->put_W6(wmax / 2);
   }
   else
   {
      // Assumes uniform girder spacing

      // use raw input here because requesting it from the bridge will cause an infinite loop.
      // bridge agent calls this during validation
      GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);
      const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      Float64 topWidth = pBridgeDesc->GetGirderTopWidth(); // we don't have a girder key so best we can do is get the top level value (which may not be valid)
         
      beam->put_W5(topWidth / 2);
      beam->put_W6(topWidth / 2);
   }

   beam->put_D1(d1);
   beam->put_D2(d2);
   beam->put_D3(d3);
   beam->put_D4(d4);
   beam->put_D5(d5);
   beam->put_D6(d6);
   beam->put_D7(d7);
   beam->put_T1(t1);
   beam->put_T2(t2);
   beam->put_C1(c1);
   beam->put_C2(0);
   beam->put_n1(0);
   beam->put_n2(0);

   PositionBeamShape(beam);

   gdrSection.QueryInterface(ppSection);
}

void BulbTeeFactory::CreateSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker,StatusItemIDType statusID,const CSegmentKey& segmentKey,ISuperstructureMemberSegment** ppSegment) const
{
   CComPtr<ISuperstructureMemberSegment> segment;
   segment.CoCreateInstance(CLSID_ThickenedFlangeBulbTeeSegment);

   ATLASSERT(segment != nullptr);

   segment.CopyTo(ppSegment);
}

void BulbTeeFactory::CreateSegmentShape(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, Float64 Xs, pgsTypes::SectionBias sectionBias, IShape** ppShape) const
{
   // Create basic beam shape from dimensions in girder library
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();

   Float64 c1;
   Float64 d1, d2, d3, d4, d5, d6, d7;
   Float64 w1, w2, w3, w4, wmin, wmax;
   Float64 t1, t2;
   GetDimensions(dimensions, c1, d1, d2, d3, d4, d5, d6, d7, w1, w2, w3, w4, wmin, wmax, t1, t2);

   CComPtr<IBulbTee2> beam;
   beam.CoCreateInstance(CLSID_BulbTee2);

   beam->put_D1(d1);
   beam->put_D2(d2);
   beam->put_D3(d3);
   beam->put_D4(d4);
   beam->put_D5(d5);
   beam->put_D6(d6);
   beam->put_D7(d7);
   beam->put_W1(w1);
   beam->put_W2(w2);
   beam->put_W3(w3);
   beam->put_W4(w4);
   beam->put_W5(wmax / 2); // dummy value... will get fixed in ConfigureBeamShape
   beam->put_W6(wmax / 2); // dummy value... will get fixed in ConfigureBeamShape
   beam->put_T1(t1);
   beam->put_T2(t2);
   beam->put_C1(c1);
   beam->put_C2(0);
   beam->put_n1(0);
   beam->put_n2(0);

   // now configure the beam based on the girder modifiers and applicable roadway effects
   ConfigureBeamShape(pBroker, pSegment, beam);

   // lastly, since we are creating a shape at a specific location, we need to apply the top flange thickening if any
   Float64 tft = GetFlangeThickening(pBroker, pSegment, Xs);
   beam->put_D1(d1 + tft);

   PositionBeamShape(beam);

   beam.QueryInterface(ppShape);
}

void BulbTeeFactory::ConfigureSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, StatusItemIDType statusID, const CSegmentKey& segmentKey, ISuperstructureMemberSegment* pSSMbrSegment) const
{
   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData*  pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   const CPrecastSegmentData* pSegment = pGirder->GetSegment(segmentKey.segmentIndex);

   bool bPrismatic = IsPrismatic(pSegment);

   bool bHasLongitudinalJoints = pBridgeDesc->HasStructuralLongitudinalJoints();

   // Build up the beam shape
   // Beam materials
   GET_IFACE2(pBroker, ILossParameters, pLossParams);
   CComPtr<IMaterial> material;
   CComPtr<IMaterial> jointMaterial;
   if (pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP)
   {
      CComPtr<IAgeAdjustedMaterial> aaMaterial;
      BuildAgeAdjustedGirderMaterialModel(pBroker, pSegment, pSSMbrSegment, &aaMaterial);
      aaMaterial.QueryInterface(&material);

      if (bHasLongitudinalJoints)
      {
         CComPtr<IAgeAdjustedMaterial> aaJointMaterial;
         BuildAgeAdjustedJointMaterialModel(pBroker, pSegment, pSSMbrSegment, &aaJointMaterial);
         aaJointMaterial.QueryInterface(&jointMaterial);
      }
   }
   else
   {
      GET_IFACE2(pBroker, IIntervals, pIntervals);
      GET_IFACE2(pBroker, IMaterials, pMaterial);
      material.CoCreateInstance(CLSID_Material);
      jointMaterial.CoCreateInstance(CLSID_Material);

      IntervalIndexType compositeJointIntervalIdx = pIntervals->GetCompositeLongitudinalJointInterval();

      IntervalIndexType nIntervals = pIntervals->GetIntervalCount();
      for (IntervalIndexType intervalIdx = 0; intervalIdx < nIntervals; intervalIdx++)
      {
         Float64 E = pMaterial->GetSegmentEc(segmentKey, intervalIdx);
         Float64 D = pMaterial->GetSegmentWeightDensity(segmentKey, intervalIdx);
         material->put_E(intervalIdx, E);
         material->put_Density(intervalIdx, D);

         Float64 Ej = pMaterial->GetLongitudinalJointEc(intervalIdx);
         Float64 Dj = pMaterial->GetLongitudinalJointWeightDensity(intervalIdx);
         jointMaterial->put_E(intervalIdx, Ej);
         jointMaterial->put_Density(intervalIdx, Dj);
      }
   }

   const GirderLibraryEntry* pGirderEntry = pGirder->GetGirderLibraryEntry();
   const auto& dimensions = pGirderEntry->GetDimensions();
   CComPtr<IGirderSection> gdrSection;
   CreateGirderSection(pBroker, statusID, dimensions, -1, -1, &gdrSection);
   CComQIPtr<IBulbTeeSection> bulbTeeSection(gdrSection);

   CComPtr<IBulbTee2> beam;
   bulbTeeSection->get_Beam(&beam);

   ConfigureBeamShape(pBroker, pSegment, beam);

   CComQIPtr<IThickenedFlangeSegment> thickenedFlangeSegment(pSSMbrSegment);
   if (pSegment->TopFlangeThickeningType == pgsTypes::tftNone)
   {
      thickenedFlangeSegment->put_FlangeThickening(0.0);
   }
   else
   {
      thickenedFlangeSegment->put_FlangeThickeningType(pSegment->TopFlangeThickeningType == pgsTypes::tftEnds ? ttEnds : ttCenter);
      thickenedFlangeSegment->put_FlangeThickening(pSegment->TopFlangeThickening);
   }

   CComQIPtr<IShape> shape(gdrSection);
   ATLASSERT(shape);

   thickenedFlangeSegment->AddShape(shape, material, nullptr);

   CComQIPtr<ILongitudinalJoints> lj(thickenedFlangeSegment);
   lj->putref_JointMaterial(jointMaterial);

   lj->put_CrossSection(jstFromAdjacentBeams);

   // the code below shows what to do for constant depth longitudinal joint
   //Float64 tj;
   //beam->get_D1(&tj);
   //lj->put_CrossSection(jstConstantDepth);
   //lj->put_JointThickness(tj);
}

void BulbTeeFactory::CreateStrandMover(const BeamFactory::Dimensions& dimensions,  Float64 Hg,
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
   Float64 d1,d2,d3,d4,d5,d6,d7;
   Float64 w1,w2,w3,w4,wmin,wmax;
   Float64 t1,t2;
   GetDimensions(dimensions,c1,d1,d2,d3,d4,d5,d6,d7,w1,w2,w3,w4,wmin,wmax,t1,t2);

   Float64 width = Min(t1,t2);
   Float64 depth = (Hg < 0 ? d1 + d2 + d3 + d4 + d5 + d6 + d7 : Hg);

   harp_rect->put_Width(width);
   harp_rect->put_Height(depth);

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

void BulbTeeFactory::ConfigureBeamShape(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, IBulbTee2* pBeam) const
{
   // pBeam is the basic section... figure out actual top width parameters
   Float64 c2, n1, n2, left, right;
   GetTopFlangeParameters(pBroker, pSegment, &c2, &n1, &n2, &left, &right);
   pBeam->put_C2(c2);
   pBeam->put_n1(n1);
   pBeam->put_n2(n2);
   pBeam->put_W5(left);
   pBeam->put_W6(right);
}

void BulbTeeFactory::PositionBeamShape(IBulbTee2* pBeam) const
{

   // Hook point is at bottom center of bounding box.
   // Adjust hook point so top center of bounding box is at (0,0)
   Float64 Hg;
   pBeam->get_CLHeight(&Hg);

   CComPtr<IPoint2d> hookPt;
   pBeam->get_HookPoint(&hookPt);
   hookPt->Offset(0, -Hg);
}
