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

void PGS::Beams::BuildAgeAdjustedGirderMaterialModel(std::shared_ptr<WBFL::EAF::Broker> pBroker,const CPrecastSegmentData* pSegment,ISuperstructureMemberSegment* segment,IAgeAdjustedMaterial** ppMaterial)
{
   const CSegmentKey& segmentKey(pSegment->GetSegmentKey());
   const CSplicedGirderData* pGirder = pSegment->GetGirder();
   std::array<bool, 2> bHasClosure = {
                           pSegment->GetClosureJoint(pgsTypes::metStart)  != nullptr, 
                           pSegment->GetClosureJoint(pgsTypes::metEnd) != nullptr
                         };

   // If this is the first segment of a girder and there is a previous group -OR-
   // if this is the last segment of a girder and there is next group, 
   // then there is a cast-in-place diaphragm between the groups. Use the deck concrete as the closure joint
   // concrete in this case.
   std::array<bool, 2> bPierDiaphragm = { 
                              (pSegment->GetPrevSegment() == nullptr && pGirder->GetGirderGroup()->GetPrevGirderGroup() != nullptr),
                              (pSegment->GetNextSegment() == nullptr && pGirder->GetGirderGroup()->GetNextGirderGroup() != nullptr)   
                            };


   // NOTE: TRICKY CODE FOR SPLICED GIRDER BEAMS
   // We need to model the material with an age adjusted modulus. The age adjusted modulus
   // is E/(1+XY) where XY is the age adjusted creep coefficient. In order to get the creep coefficient
   // we need the Volume and Surface Area of the segment (for the V/S ratio). This method
   // gets called during the creation of the bridge model. The bridge model is not
   // ready to compute V or S. Calling IMaterial::GetSegmentAgeAdjustedEc() will cause
   // recursion and validation errors. Using the age adjusted material object we can
   // delay the calls to GetAgeAdjustedEc until well after the time the bridge model
   // is validated.
   GET_IFACE2(pBroker,IMaterials,pMaterials);

   CComObject<CAgeAdjustedMaterial>* pSegmentMaterial;
   CComObject<CAgeAdjustedMaterial>::CreateInstance(&pSegmentMaterial);
   CComPtr<IAgeAdjustedMaterial> segmentMaterial = pSegmentMaterial;
   segmentMaterial->InitSegment(segmentKey,pMaterials);

   segmentMaterial.CopyTo(ppMaterial);

   CComQIPtr<ISplicedGirderSegment> pSplicedSegment(segment);
   if ( pSplicedSegment )
   {
      for ( int i = 0; i < 2; i++ )
      {
         EndType endType = (EndType)i;
         if ( bHasClosure[endType] )
         {
            CClosureKey closureKey;
            if ( endType == etStart )
            {
               closureKey = CClosureKey(segmentKey.groupIndex,segmentKey.girderIndex,segmentKey.segmentIndex-1);
            }
            else
            {
               closureKey = segmentKey;
            }

            CComObject<CAgeAdjustedMaterial>* pClosureMaterial;
            CComObject<CAgeAdjustedMaterial>::CreateInstance(&pClosureMaterial);
            CComPtr<IAgeAdjustedMaterial> closureMaterial = pClosureMaterial;
            closureMaterial->InitClosureJoint(closureKey,pMaterials);

            pSplicedSegment->put_ClosureJointForegroundMaterial(endType,closureMaterial);
            pSplicedSegment->put_ClosureJointBackgroundMaterial(endType,nullptr);
         }
         else if ( bPierDiaphragm[endType] )
         {
            // need to get deck casting region index
            std::vector<const CPierData2*> vPiers = pSegment->GetPiers();
            const CPierData2* pPier = (endType == etStart ? vPiers.front() : vPiers.back());
            PierIndexType pierIdx = pPier->GetIndex();
            SpanIndexType spanIdx = (SpanIndexType)(pierIdx);
            if (endType == etEnd)
            {
               spanIdx--;
            }

            const auto* pTimelineMgr = pSegment->GetGirder()->GetGirderGroup()->GetBridgeDescription()->GetTimelineManager();
            EventIndexType castDeckEventIdx = pTimelineMgr->GetCastDeckEventIndex();
            ATLASSERT(castDeckEventIdx != INVALID_INDEX);
            const auto* pTimelineEvent = pTimelineMgr->GetEventByIndex(castDeckEventIdx);
            ATLASSERT(pTimelineEvent && pTimelineEvent->GetCastDeckActivity().IsEnabled());
            const auto& castDeckActivity = pTimelineEvent->GetCastDeckActivity();
            IndexType deckCastingRegionIdx = INVALID_INDEX;
            if (castDeckActivity.GetCastingType() == CCastDeckActivity::Staged)
            {
               const auto& regions = castDeckActivity.GetCastingRegions();
               IndexType nRegions = castDeckActivity.GetCastingRegionCount();
               for (IndexType regionIdx = 0; regionIdx < nRegions; regionIdx++)
               {
                  if ( (regions[regionIdx].m_Type == CCastingRegion::Pier && regions[regionIdx].m_Index == pierIdx) ||
                       (regions[regionIdx].m_Type == CCastingRegion::Span && regions[regionIdx].m_Index == spanIdx)
                     )
                  {
                     deckCastingRegionIdx = regionIdx;
                     break;
                  }
               }

               ATLASSERT(deckCastingRegionIdx != INVALID_INDEX);
            }
            else
            {
               deckCastingRegionIdx = 0;
            }

            CComObject<CAgeAdjustedMaterial>* pDiaphragmMaterial;
            CComObject<CAgeAdjustedMaterial>::CreateInstance(&pDiaphragmMaterial);
            CComPtr<IAgeAdjustedMaterial> diaphragmMaterial = pDiaphragmMaterial;
            diaphragmMaterial->InitDeck(deckCastingRegionIdx,pMaterials);

            pSplicedSegment->put_ClosureJointForegroundMaterial(endType,diaphragmMaterial);
            pSplicedSegment->put_ClosureJointBackgroundMaterial(endType,nullptr);
         }
      }
   }
}

void PGS::Beams::BuildAgeAdjustedJointMaterialModel(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData* pSegment, ISuperstructureMemberSegment* segment, IAgeAdjustedMaterial** ppMaterial)
{
   const CSegmentKey& segmentKey(pSegment->GetSegmentKey());
   const CSplicedGirderData* pGirder = pSegment->GetGirder();

   // NOTE: TRICKY CODE FOR SPLICED GIRDER BEAMS
   // We need to model the material with an age adjusted modulus. The age adjusted modulus
   // is E/(1+XY) where XY is the age adjusted creep coefficient. In order to get the creep coefficient
   // we need the Volume and Surface Area of the segment (for the V/S ratio). This method
   // gets called during the creation of the bridge model. The bridge model is not
   // ready to compute V or S. Calling IMaterial::GetSegmentAgeAdjustedEc() will cause
   // recursion and validation errors. Using the age adjusted material object we can
   // delay the calls to GetAgeAdjustedEc until well after the time the bridge model
   // is validated.
   GET_IFACE2(pBroker, IMaterials, pMaterials);

   CComObject<CAgeAdjustedMaterial>* pJointMaterial;
   CComObject<CAgeAdjustedMaterial>::CreateInstance(&pJointMaterial);
   CComPtr<IAgeAdjustedMaterial> jointMaterial = pJointMaterial;
   jointMaterial->InitLongitudinalJoint(segmentKey, pMaterials);

   jointMaterial.CopyTo(ppMaterial);
}

void PGS::Beams::MakeRectangle(Float64 width, Float64 depth, Float64 xOffset, Float64 yOffset,IShape** ppShape)
{
   CComPtr<IRectangle> harp_rect;
   HRESULT hr = harp_rect.CoCreateInstance(CLSID_Rect);
   ATLASSERT(SUCCEEDED(hr));

   harp_rect->put_Width(width);
   harp_rect->put_Height(depth);

   Float64 hook_offset = 0.0;

   CComPtr<IPoint2d> hook;
   hook.CoCreateInstance(CLSID_Point2d);
   hook->Move(xOffset, yOffset - depth / 2.0);

   harp_rect->putref_HookPoint(hook);

   harp_rect->get_Shape(ppShape);
}
