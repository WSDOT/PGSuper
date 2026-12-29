// These functions of CBridgeAgentImp built the COM generic bridge model. CBridgeModelBuilder, CPierBuilder,
// CTendonBuilder, CGirderReinforcementBuilder and CDeckBoundaryBuilder replace them. This file isn't compiled.

bool CBridgeAgentImp::LayoutGirders(const CBridgeDescription2* pBridgeDesc)
{
   // at this point, the girder layout lines have been constructed in the bridge geometry model.
   // in this method we will create and configure superstructure members and segments for the generic bridge model.
   // we will also create precast girder objects and assign them to the superstructure members
   CComPtr<IBridgeGeometry> geometry;
   m_BridgeGeometry->QueryInterface(&geometry);

   Float64 gross_slab_depth = pBridgeDesc->GetDeckDescription()->GrossDepth;
   pgsTypes::SupportedDeckType deckType = pBridgeDesc->GetDeckDescription()->GetDeckType();
   pgsTypes::HaunchShapeType haunchShape = pBridgeDesc->GetDeckDescription()->HaunchShape;

   GroupIndexType nGroups = pBridgeDesc->GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(grpIdx);

      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CGirderKey girderKey(grpIdx,gdrIdx);

         const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

         // get the girder library entry
         const GirderLibraryEntry* pGirderEntry = GetGirderLibraryEntry(girderKey);

         auto beamFactory = pGirderEntry->GetBeamFactory();

         // create a superstructure member
         CComPtr<ISuperstructureMember> ssmbr;
         IDType leftSSMbrID, thisSSMbrID, rightSSMbrID;
         GetSuperstructureMemberIDs(grpIdx, gdrIdx, nGirders, &leftSSMbrID, &thisSSMbrID, &rightSSMbrID);
         m_Bridge->CreateSuperstructureMember(thisSSMbrID,leftSSMbrID,rightSSMbrID,&ssmbr);

         SegmentIndexType nSegments = pGirder->GetSegmentCount();

         // first layout all segments in this girder (this connects the segments
         // together so the overall girder line geometry is correct).
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CSegmentKey segmentKey(girderKey,segIdx);

            // Let beam factory build segments as necessary to represent the beam
            CComPtr<ISuperstructureMemberSegment> segment;
            beamFactory->CreateSegment(m_pBroker,m_StatusGroupID,segmentKey,&segment);
            ssmbr->AddSegment(segment);

            // associate girder line with segment so segment has plan view geometry
            IDType girderLineID = ::GetGirderSegmentLineID(segmentKey);
            CComPtr<IGirderLine> girderLine;
            geometry->FindGirderLine(girderLineID,&girderLine);

            segment->putref_GirderLine(girderLine);
         }

         // WARNING: You will be tempted to combine this loop with the one above. Don't do it.
         // This loop requires all the segments to be connected together in the bridge model.
         // That is what the loop above does when the beam factory creates the girder line layout.
         for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
         {
            CComPtr<ISuperstructureMemberSegment> segment;
            ssmbr->get_Segment(segIdx, &segment);

            const CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
            CSegmentKey segmentKey(pSegment->GetSegmentKey());

            // Make sure any pre-computed data in the segment is cleared out
            pSegment->ClearComputedCache();

            // Now that the segment is wired up to its girder line, configure its cross section, materials, etc.
            beamFactory->ConfigureSegment(m_pBroker, m_StatusGroupID, segmentKey, segment);

            segment->put_Precamber(pSegment->Precamber);

            // assign a precast girder model to the segment
            CComPtr<IPrecastGirder> girder;
            HRESULT hr = girder.CoCreateInstance(CLSID_PrecastGirder);
            if (FAILED(hr) || girder == nullptr)
            {
               THROW_UNWIND(_T("Precast girder object not created"), -1);
            }
            girder->Initialize(segment);
            CComQIPtr<IItemData> item_data(segment);
            item_data->AddItemData(CComBSTR(_T("Precast Girder")), girder);

            // ALSO SEE LayoutSsmHaunchesAdimInput() for additional configuration steps
         } // segment loop

      } // girder loop

      // now that all the girders are layed out, we can layout the rebar
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CGirderKey girderKey(grpIdx,gdrIdx);

         const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

         SegmentIndexType nSegments = pGirder->GetSegmentCount();
         for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
         {
            CSegmentKey segmentKey(girderKey.groupIndex,girderKey.girderIndex,segIdx);

            LayoutSegmentRebar(segmentKey);

            if ( segIdx != nSegments-1 )
            {
               LayoutClosureJointRebar(segmentKey);
            }
         } // segment loop
      } // girder loop
   } // group loop
   return true;
}

void CBridgeAgentImp::LayoutTendons(const CBridgeDescription2* pBridgeDesc)
{
   // the height of the girders, and with it the elevation of the ducts, comes from the native bridge model
   for (GroupIndexType grpIdx = 0; grpIdx < pBridgeDesc->GetGirderGroupCount(); grpIdx++)
   {
      const auto* pGroup = pBridgeDesc->GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
      {
         const auto* pGirder = pGroup->GetGirder(gdrIdx);
         const CGirderKey girderKey(grpIdx, gdrIdx);
         CComPtr<ISuperstructureMember> ssmbr;
         GetSuperstructureMember(girderKey, &ssmbr);
         for (SegmentIndexType segIdx = 0; segIdx < pGirder->GetSegmentCount(); segIdx++)
         {
            CComPtr<ISuperstructureMemberSegment> segment;
            ssmbr->get_Segment(segIdx, &segment);
            CComPtr<IPrecastGirder> girder;
            GetGirder(CSegmentKey(girderKey, segIdx), &girder);
            CComPtr<ITendonCollection> segmentTendons;
            if (CreateTendons(pGirder->GetSegment(segIdx), segment, &segmentTendons)) girder->putref_Tendons(segmentTendons);
         }

         CComQIPtr<IItemData> ssmbrItemData(ssmbr); // spliced girders know how to use the tendons
         CComPtr<ITendonCollection> tendons;
         if (CreateTendons(pBridgeDesc, girderKey, ssmbr, &tendons)) ssmbrItemData->AddItemData(CComBSTR(_T("Tendons")), tendons);
      }
   }
}

void CBridgeAgentImp::GetHaunchDepth4BySpanInput(const CPrecastSegmentData* pSegment,const CBridgeDescription2* pBridgeDesc, CComPtr<IHaunchDepthFunction>& pHaunchFunction)
{
   CSegmentKey segmentKey = pSegment->GetSegmentKey();
   GirderIndexType gdrIdx = segmentKey.girderIndex;

   SpanIndexType startSpanIdx = pSegment->GetSpan(pgsTypes::metStart)->GetIndex();
   SpanIndexType endSpanIdx = pSegment->GetSpan(pgsTypes::metEnd)->GetIndex();

   // Two cases here. 1) segment is entirely within one span, and 2) multiple spans cross segment
   if (startSpanIdx == endSpanIdx)
   {
      SpanIndexType spanIdx = startSpanIdx;

      // Use girderline coordinates to measure relative locations of segment<->span locations
      Float64 xStartSegment = ConvertSegmentCoordinateToGirderlineCoordinate(segmentKey, 0.0);

      CSpanKey spanKey(spanIdx, gdrIdx);
      Float64 spanLength = GetSpanLength(spanKey); // this is cl pier to cl pier
      pgsPointOfInterest spanPoi = ConvertSpanPointToPoi(spanKey, 0.0);
      Float64 xStartSpan = ConvertPoiToGirderlineCoordinate(spanPoi);

      // Haunch is direct input across spans. 
      const CSpanData2* pSpan = pBridgeDesc->GetSpan(spanIdx);
      std::vector<Float64> spanHaunches = pSpan->GetDirectHaunchDepths(gdrIdx);

      CComPtr<IDblArray> pHaunchDepths;
      pHaunchDepths.CoCreateInstance(CLSID_DblArray);
      for (auto haunch : spanHaunches)
      {
         pHaunchDepths->Add(haunch);
      }

      // We can use the simple haunch function since segment lies entirely within span
      CComPtr<ISimpleHaunchDepthFunction> pSimpleHaunchDepthFunction;
      pSimpleHaunchDepthFunction.CoCreateInstance(CLSID_SimpleHaunchDepthFunction);
      pSimpleHaunchDepthFunction.QueryInterface(&pHaunchFunction);      // let smart pointer handle cast

      Float64 spanStartOffset = xStartSpan - xStartSegment;

      pSimpleHaunchDepthFunction->Initialize(spanStartOffset, spanLength, pHaunchDepths);
   }
   else
   {
      // More than one span crosses segment. We need to use the composite haunch function
      CComPtr<ICompositeHaunchDepthFunction> pCompositeHaunchDepthFunction;
      pCompositeHaunchDepthFunction.CoCreateInstance(CLSID_CompositeHaunchDepthFunction);
      pCompositeHaunchDepthFunction.QueryInterface(&pHaunchFunction);

      // Use girderline coordinates to measure relative locations of segment<->span locations
      Float64 xStartSegment = ConvertSegmentCoordinateToGirderlineCoordinate(segmentKey, 0.0);

      for (SpanIndexType spanIdx = startSpanIdx; spanIdx <= endSpanIdx; spanIdx++)
      {
         CSpanKey spanKey(spanIdx, gdrIdx);
         Float64 spanLength = GetSpanLength(spanKey); // this is cl pier to cl pier
         pgsPointOfInterest spanPoi = ConvertSpanPointToPoi(spanKey, 0.0);
         Float64 xStartSpan = ConvertPoiToGirderlineCoordinate(spanPoi);

         const CSpanData2* pSpan = pBridgeDesc->GetSpan(spanIdx);
         std::vector<Float64> spanHaunches = pSpan->GetDirectHaunchDepths(gdrIdx);
         CComPtr<IDblArray> pHaunchDepths;
         pHaunchDepths.CoCreateInstance(CLSID_DblArray);
         for (auto haunch : spanHaunches)
         {
            pHaunchDepths->Add(haunch);
         }

         Float64 spanStartOffset = xStartSpan - xStartSegment;

         if (spanIdx == startSpanIdx)
         {
            pCompositeHaunchDepthFunction->Initialize(spanStartOffset, spanLength, pHaunchDepths);
         }
         else
         {
            pCompositeHaunchDepthFunction->AddLayout(spanLength, pHaunchDepths);
         }
      }
   }
}

bool CBridgeAgentImp::LayoutDeck(const CBridgeDescription2* pBridgeDesc)
{
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
   pgsTypes::SupportedDeckType deckType = pDeck->GetDeckType();

   CGirderKey girderKey(0,0);
   IntervalIndexType compositeIntervalIdx = GetLastCompositeInterval();
   IntervalIndexType overlayIntervalIdx = m_IntervalManager.GetOverlayInterval();
   IntervalIndexType liveLoadIntervalIdx = m_IntervalManager.GetLiveLoadInterval();

   // put the wearing surface into the generic bridge model
   if ( pDeck->WearingSurface == pgsTypes::wstSacrificialDepth || 
        pDeck->WearingSurface == pgsTypes::wstFutureOverlay ||
        (pDeck->WearingSurface == pgsTypes::wstOverlay && liveLoadIntervalIdx < overlayIntervalIdx) // when live load comes before the overlay, the overlay is treated as a "future" overlay
      )
   {
      m_Bridge->put_SacrificialDepth(pDeck->SacrificialDepth);
      m_Bridge->put_SacrificialDepthStage(compositeIntervalIdx);
   }
   else
   {
      m_Bridge->put_SacrificialDepth(0);
      m_Bridge->put_SacrificialDepthStage(INVALID_INDEX);
   }

   if ( pDeck->WearingSurface == pgsTypes::wstOverlay || pDeck->WearingSurface == pgsTypes::wstFutureOverlay )
   {
      if ( pDeck->bInputAsDepthAndDensity )
      {
         m_Bridge->put_WearingSurfaceDepth(pDeck->OverlayDepth);
         m_Bridge->put_WearingSurfaceDensity(pDeck->OverlayDensity);
      }
      else
      {
         // depth not explicitly input... estimate based on 140 pcf material
         Float64 density = WBFL::Units::ConvertToSysUnits(140.0,WBFL::Units::Measure::LbfPerFeet3);
         m_Bridge->put_WearingSurfaceDensity(density);
         Float64 g = WBFL::Units::System::GetGravitationalAcceleration();
         Float64 depth = (pDeck->OverlayWeight/g) / density;
         m_Bridge->put_WearingSurfaceDepth(depth);
      }

      m_Bridge->put_WearingSurfaceStage(overlayIntervalIdx);
   }
   else
   {
      m_Bridge->put_WearingSurfaceDepth(0);
      m_Bridge->put_WearingSurfaceDensity(0);
      m_Bridge->put_WearingSurfaceStage(INVALID_INDEX);
   }

   CComPtr<IBridgeDeck> deck;

   if ( IsAdjustableWidthDeck(deckType) )
   {
      if ( pDeck->DeckEdgePoints.size() == 1 )
      {
         LayoutSimpleDeck(pBridgeDesc,&deck);
      }
      else
      {
         LayoutFullDeck(pBridgeDesc,&deck);
      }
   }
   else
   {
      LayoutOverlayDeck(pBridgeDesc,&deck);
   }

   if ( deck )
   {
      LayoutDeckRebar(pDeck,deck);

      // put the deck in the bridge model before creating the deck material
      // for time-step analysis we need age adjusted concrete and it depends on 
      // deck geometry parameters (V/S). The bridge model needs the deck to compute
      // these parameters.
      m_Bridge->putref_Deck(deck);

      if (!AssignDeckMaterial(pBridgeDesc, deck))
         return false;
   }


   return true;
}

bool CBridgeAgentImp::AssignDeckMaterial(const CBridgeDescription2* pBridgeDesc, IBridgeDeck* pDeck)
{
   GET_IFACE(ILossParameters, pLossParams);
   bool bTimeStepAnalysis = (pLossParams->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP ? true : false);

   CComQIPtr<ICastSlab> castSlab(pDeck);
   CComQIPtr<IPrecastSlab> precastSlab(pDeck);
   CComQIPtr<IOverlaySlab> overlaySlab(pDeck);

   const auto* pTimelineMgr = pBridgeDesc->GetTimelineManager();
   EventIndexType castDeckEventIdx = pTimelineMgr->GetCastDeckEventIndex();
   ATLASSERT(castDeckEventIdx != INVALID_INDEX);
   const auto* pTimelineEvent = pTimelineMgr->GetEventByIndex(castDeckEventIdx);
   ATLASSERT(pTimelineEvent && pTimelineEvent->GetCastDeckActivity().IsEnabled());
   const auto& castDeckActivity = pTimelineEvent->GetCastDeckActivity();
   const auto& regions = castDeckActivity.GetCastingRegions();
   IndexType nRegions = castDeckActivity.GetCastingRegionCount();
#if defined _DEBUG
   if (overlaySlab)
   {
      ATLASSERT(nRegions == 1); // there can only be one region for overlay slabs (casting regions not available for this type)
   }
#endif
   for (IndexType regionIdx = 0; regionIdx < nRegions; regionIdx++)
   {
      const auto& region(regions[regionIdx]);

      CComPtr<IMaterial> deck_material;
      if (bTimeStepAnalysis)
      {
         GET_IFACE(IMaterials, pMaterials);
         CComPtr<IAgeAdjustedMaterial> age_adjusted_material;
         HRESULT hr = age_adjusted_material.CoCreateInstance(CLSID_AgeAdjustedMaterial);
         ATLASSERT(SUCCEEDED(hr));

         age_adjusted_material->InitDeck(regionIdx,pMaterials);

         age_adjusted_material.QueryInterface(&deck_material);
      }
      else
      {
         deck_material.CoCreateInstance(CLSID_Material);
         IntervalIndexType nIntervals = m_IntervalManager.GetIntervalCount();
         for (IntervalIndexType intervalIdx = 0; intervalIdx < nIntervals; intervalIdx++)
         {
            Float64 E = GetDeckEc(regionIdx,intervalIdx);
            Float64 D = GetDeckWeightDensity(regionIdx,intervalIdx);

            deck_material->put_E(intervalIdx, E);
            deck_material->put_Density(intervalIdx, D);
         }
      }

      if (castSlab)
      {
         CComPtr<ICastingRegions> regions;
         castSlab->get_CastingRegions(&regions);
         CComPtr<ICastingRegion> region;
         regions->get_Item(regionIdx, &region);
         region->putref_Material(deck_material);
      }
      else if (precastSlab)
      {
         CComPtr<ICastingRegions> regions;
         precastSlab->get_CastingRegions(&regions);
         CComPtr<ICastingRegion> region;
         regions->get_Item(regionIdx, &region);
         region->putref_Material(deck_material);
      }
      else
      {
         overlaySlab->putref_Material(deck_material);
      }
   }

   return true;
}

void CBridgeAgentImp::NoDeckEdgePoint(GroupIndexType grpIdx,SegmentIndexType segIdx,pgsTypes::MemberEndType end,DirectionType side,IPoint2d** ppPoint) const
{
   GET_IFACE(IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(grpIdx);

   GirderIndexType gdrIdx;
   if ( side == qcbLeft )
   {
      gdrIdx = 0;
   }
   else
   {
      gdrIdx = pGroup->GetGirderCount()-1;
   }

   CSegmentKey segmentKey(grpIdx,gdrIdx,segIdx);

   Float64 location;
   if ( end == pgsTypes::metStart )
   {
      location = 0.0;
   }
   else
   {
      location = GetSegmentLength(segmentKey);
   }

   pgsPointOfInterest poi = GetPointOfInterest(segmentKey, location); // want to get a real poi
   const auto girder_section = GetGirderSection(poi);

   const auto [wLeft, wRight] = girder_section->GetTopWidth();

   Float64 offset = (side == qcbLeft ? wLeft : -wRight); // offset from girder line to edge of girder

   CComPtr<IGirderLine> girderLine;
   GetGirderLine(segmentKey, &girderLine);

   CComPtr<IPoint2d> point_on_girder;
   HRESULT hr = girderLine->get_PierPoint(end == pgsTypes::metStart ? etStart : etEnd,&point_on_girder);
   ATLASSERT(SUCCEEDED(hr));

   CComPtr<IDirection> girder_direction;
   girderLine->get_Direction(&girder_direction); // bearing of girder

   CComPtr<IDirection> normal;
   girder_direction->Increment(CComVariant(PI_OVER_2),&normal);// rotate 90 to make a normal to the girder

   CComQIPtr<ILocate2> locate(m_CogoEngine);
   CComPtr<IPoint2d> point_on_edge;
   hr = locate->ByDistDir(point_on_girder,offset,CComVariant(normal),0.00,&point_on_edge);
   ATLASSERT(SUCCEEDED(hr));

   (*ppPoint) = point_on_edge;
   (*ppPoint)->AddRef();
}

bool CBridgeAgentImp::LayoutOverlayDeck(const CBridgeDescription2* pBridgeDesc,IBridgeDeck** ppDeck)
{
   // There isn't an explicit deck in this case, so layout of the slab must be done
   // based on the girder geometry. Update the bridge model now so that the girder geometry is correct
   //m_Bridge->UpdateBridgeModel(GF_GIRDERS);

   CComPtr<IBridgeGeometry> bridgeGeometry;
   m_BridgeGeometry->QueryInterface(&bridgeGeometry);

   IDType alignmentID;
   bridgeGeometry->get_BridgeAlignmentID(&alignmentID);

   HRESULT hr = S_OK;
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
   pgsTypes::SupportedDeckType deckType = pDeck->GetDeckType();

   ATLASSERT( deckType == pgsTypes::sdtNone || deckType == pgsTypes::sdtCompositeOverlay || deckType == pgsTypes::sdtNonstructuralOverlay);

   // create path objects that represent the deck edges
   CComPtr<IPath> left_path, right_path;
   CreateOverlayDeckEdgePaths(pBridgeDesc,&left_path,&right_path);

   // store the deck edge paths as layout lines in the bridge geometry model
   CComPtr<ISimpleLayoutLineFactory> layoutLineFactory;
   layoutLineFactory.CoCreateInstance(CLSID_SimpleLayoutLineFactory);
   layoutLineFactory->AddPath(LEFT_DECK_EDGE_LAYOUT_LINE_ID,left_path);
   layoutLineFactory->AddPath(RIGHT_DECK_EDGE_LAYOUT_LINE_ID,right_path);
   bridgeGeometry->AddLayoutLineFactory(layoutLineFactory);

   // create the deck boundary
   CComPtr<ISimpleDeckBoundaryFactory> deckBoundaryFactory;
   deckBoundaryFactory.CoCreateInstance(CLSID_SimpleDeckBoundaryFactory);
   deckBoundaryFactory->put_TransverseEdgeID( etStart, GetPierLineID(0) );
   deckBoundaryFactory->put_TransverseEdgeType(etStart, setPier);
   deckBoundaryFactory->put_TransverseEdgeID( etEnd, GetPierLineID(pBridgeDesc->GetPierCount()-1) ); 
   deckBoundaryFactory->put_TransverseEdgeType(etEnd, setPier);
   deckBoundaryFactory->put_EdgeID(stLeft, LEFT_DECK_EDGE_LAYOUT_LINE_ID); 
   deckBoundaryFactory->put_EdgeID(stRight, RIGHT_DECK_EDGE_LAYOUT_LINE_ID);

   bridgeGeometry->AddDeckBoundaryFactory(deckBoundaryFactory); 

   // get the deck boundary
   CComPtr<IDeckBoundary> deckBoundary;
   bridgeGeometry->get_DeckBoundary(&deckBoundary);

   if ( deckType == pgsTypes::sdtNone )
   {
      (*ppDeck) = nullptr;
      return true;
   }

   // create the specific deck type
   CComPtr<IOverlaySlab> slab;
   slab.CoCreateInstance(CLSID_OverlaySlab);

   slab->put_GrossDepth(pDeck->GrossDepth);

   slab.QueryInterface(ppDeck);

   (*ppDeck)->put_Composite( deckType == pgsTypes::sdtCompositeOverlay ? VARIANT_TRUE : VARIANT_FALSE );
   (*ppDeck)->putref_DeckBoundary(deckBoundary);


   return true;
}

bool CBridgeAgentImp::LayoutSimpleDeck(const CBridgeDescription2* pBridgeDesc,IBridgeDeck** ppDeck)
{
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
   pgsTypes::SupportedDeckType deckType = pDeck->GetDeckType();

   ATLASSERT( deckType == pgsTypes::sdtCompositeSIP || deckType == pgsTypes::sdtCompositeCIP );
   ATLASSERT( pDeck->DeckEdgePoints.size() == 1 );

   Float64 alignment_offset = pBridgeDesc->GetAlignmentOffset();

   // this is a simple deck edge that parallels the alignment
   CDeckPoint deckPoint = *(pDeck->DeckEdgePoints.begin());

   Float64 left_offset;
   Float64 right_offset;

   if ( deckPoint.MeasurementType == pgsTypes::omtAlignment )
   {
      // deck edge is measured from the alignment
      left_offset  = -deckPoint.LeftEdge;
      right_offset = deckPoint.RightEdge;
   }
   else
   {
      // deck edge is measured from the CL bridge. compute the offsets from the alignment
      left_offset  = alignment_offset - deckPoint.LeftEdge;
      right_offset = alignment_offset + deckPoint.RightEdge;
   }

   //
   // Create slab model in new BridgeGeometry sub-system
   //
   CComPtr<IBridgeGeometry> bridgeGeometry;
   m_BridgeGeometry->QueryInterface(&bridgeGeometry);

   PierIndexType nPiers = pBridgeDesc->GetPierCount();

   IDType alignmentID;
   bridgeGeometry->get_BridgeAlignmentID(&alignmentID);

   // Create slab edge paths
   CComPtr<IAlignmentOffsetLayoutLineFactory> factory;
   factory.CoCreateInstance(CLSID_AlignmentOffsetLayoutLineFactory);
   factory->put_AlignmentID(alignmentID);
   factory->put_LayoutLineID(LEFT_DECK_EDGE_LAYOUT_LINE_ID); // left edge
   factory->put_Offset(left_offset);
   bridgeGeometry->AddLayoutLineFactory(factory);

   factory.Release();
   factory.CoCreateInstance(CLSID_AlignmentOffsetLayoutLineFactory);
   factory->put_AlignmentID(alignmentID);
   factory->put_LayoutLineID(RIGHT_DECK_EDGE_LAYOUT_LINE_ID); // right edge
   factory->put_Offset(right_offset);
   bridgeGeometry->AddLayoutLineFactory(factory);

   CComPtr<ISimpleDeckBoundaryFactory> deckBoundaryFactory;
   deckBoundaryFactory.CoCreateInstance(CLSID_SimpleDeckBoundaryFactory);
   deckBoundaryFactory->put_TransverseEdgeID( etStart, GetPierLineID(0) );
   deckBoundaryFactory->put_TransverseEdgeType(etStart, setPier);
   deckBoundaryFactory->put_TransverseEdgeID( etEnd, GetPierLineID(nPiers-1) ); 
   deckBoundaryFactory->put_TransverseEdgeType(etEnd, setPier);
   deckBoundaryFactory->put_EdgeID(stLeft,LEFT_DECK_EDGE_LAYOUT_LINE_ID); 
   deckBoundaryFactory->put_EdgeID(stRight,RIGHT_DECK_EDGE_LAYOUT_LINE_ID);

//   // this is a fake slab break just for testing and an example on how to model it
//   // when we actually use it
//   factory->put_Offset(left_offset-0.5);
//   factory->put_LayoutLineID(-1001); // left edge
//   bridgeGeometry->CreateLayoutLines(factory);
//   factory->put_LayoutLineID(-2001); // right edge
//   factory->put_Offset(right_offset+0.5);
//   bridgeGeometry->CreateLayoutLines(factory);
//   deckBoundaryFactory->put_BreakEdge(etStart,stLeft,VARIANT_TRUE);
//   deckBoundaryFactory->put_BreakEdge(etEnd,  stLeft, VARIANT_TRUE);
//   deckBoundaryFactory->put_BreakEdge(etStart,stRight,VARIANT_TRUE);
//   deckBoundaryFactory->put_BreakEdge(etEnd,  stRight,VARIANT_TRUE);
//   deckBoundaryFactory->put_EdgeBreakID(stLeft,-1001);
//   deckBoundaryFactory->put_EdgeBreakID(stRight,-2001);

   bridgeGeometry->AddDeckBoundaryFactory(deckBoundaryFactory); 

   CComPtr<IDeckBoundary> deckBoundary;
   bridgeGeometry->get_DeckBoundary(&deckBoundary);

   if ( deckType == pgsTypes::sdtCompositeCIP )
   {
      LayoutCompositeCIPDeck(pBridgeDesc,deckBoundary,ppDeck);
   }
   else if ( deckType == pgsTypes::sdtCompositeSIP )
   {
      LayoutCompositeSIPDeck(pBridgeDesc,deckBoundary,ppDeck);
   }
   else
   {
      ATLASSERT(false); // shouldn't get here
   }

   return true;
}

bool CBridgeAgentImp::LayoutFullDeck(const CBridgeDescription2* pBridgeDesc,IBridgeDeck** ppDeck)
{
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
   pgsTypes::SupportedDeckType deckType = pDeck->GetDeckType();

   ATLASSERT( deckType == pgsTypes::sdtCompositeSIP || deckType == pgsTypes::sdtCompositeCIP );
   ATLASSERT( 1 < pDeck->DeckEdgePoints.size() );

   // the deck edge is described by a series of points. the transitions
   // between the points can be parallel to alignment, linear or spline. 
   // for spline transitions a cubic spline will be used. 
   // for parallel transitions, a parallel alignment sub-path will be used.
   CComPtr<IAlignment> alignment;
   m_BridgeGeometry->get_BridgeAlignment(&alignment);

   CComPtr<IBridgeGeometry> geometry;
   m_BridgeGeometry->QueryInterface(&geometry);

   // create the path objects for the edge of deck
   CComPtr<IPath> left_path, right_path;
   CDeckEdgeBuilder deck_edge_builder;
   deck_edge_builder.BuildDeckEdges(pBridgeDesc,m_CogoEngine,alignment,&left_path,&right_path);

   // store the deck edge paths as layout lines in the bridge geometry model
   CComPtr<ISimpleLayoutLineFactory> layoutLineFactory;
   layoutLineFactory.CoCreateInstance(CLSID_SimpleLayoutLineFactory);
   layoutLineFactory->AddPath(LEFT_DECK_EDGE_LAYOUT_LINE_ID,left_path);
   layoutLineFactory->AddPath(RIGHT_DECK_EDGE_LAYOUT_LINE_ID,right_path);
   geometry->AddLayoutLineFactory(layoutLineFactory);

   // create the bridge deck boundary
   CComPtr<ISimpleDeckBoundaryFactory> deckBoundaryFactory;
   deckBoundaryFactory.CoCreateInstance(CLSID_SimpleDeckBoundaryFactory);
   deckBoundaryFactory->put_TransverseEdgeID(etStart,::GetPierLineID(0));
   deckBoundaryFactory->put_TransverseEdgeType(etStart,setPier);
   deckBoundaryFactory->put_TransverseEdgeID(etEnd,::GetPierLineID(pBridgeDesc->GetPierCount()-1));
   deckBoundaryFactory->put_TransverseEdgeType(etEnd,setPier);
   deckBoundaryFactory->put_EdgeID(stLeft,LEFT_DECK_EDGE_LAYOUT_LINE_ID);
   deckBoundaryFactory->put_EdgeID(stRight,RIGHT_DECK_EDGE_LAYOUT_LINE_ID);
   geometry->AddDeckBoundaryFactory(deckBoundaryFactory);

   // get the deck boundary
   CComPtr<IDeckBoundary> deckBoundary;
   geometry->get_DeckBoundary(&deckBoundary);

   if ( deckType == pgsTypes::sdtCompositeCIP )
   {
      LayoutCompositeCIPDeck(pBridgeDesc,deckBoundary,ppDeck);
   }
   else if ( deckType == pgsTypes::sdtCompositeSIP )
   {
      LayoutCompositeSIPDeck(pBridgeDesc,deckBoundary,ppDeck);
   }
   else
   {
      ATLASSERT(false); // shouldn't get here
   }

   return true;
}

bool CBridgeAgentImp::LayoutCompositeCIPDeck(const CBridgeDescription2* pBridgeDesc,IDeckBoundary* pBoundary,IBridgeDeck** ppDeck)
{
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();

   CComPtr<ICastSlab> slab;
   slab.CoCreateInstance(CLSID_CastSlab);

   slab->put_GrossDepth(pDeck->GrossDepth);
   slab->SetOverhang(pDeck->OverhangEdgeDepth[pgsTypes::stLeft], (DeckOverhangTaper)pDeck->OverhangTaper[pgsTypes::stLeft], pDeck->OverhangEdgeDepth[pgsTypes::stRight], (DeckOverhangTaper)pDeck->OverhangTaper[pgsTypes::stRight]);

   CComPtr<ICastingRegions> castingRegions;
   slab->get_CastingRegions(&castingRegions);
   if (!LayoutDeckCastingRegions(pBridgeDesc, castingRegions))
   {
      return false;
   }

   slab.QueryInterface(ppDeck);

   (*ppDeck)->put_Composite( VARIANT_TRUE );
   (*ppDeck)->putref_DeckBoundary(pBoundary);

   return true;
}

bool CBridgeAgentImp::LayoutCompositeSIPDeck(const CBridgeDescription2* pBridgeDesc,IDeckBoundary* pBoundary,IBridgeDeck** ppDeck)
{
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();

   CComPtr<IPrecastSlab> slab;
   slab.CoCreateInstance(CLSID_PrecastSlab);

   slab->put_PanelDepth(pDeck->PanelDepth);
   slab->put_CastDepth(pDeck->GrossDepth); // interpreted as cast depth
   slab->SetOverhang(pDeck->OverhangEdgeDepth[pgsTypes::stLeft], (DeckOverhangTaper)pDeck->OverhangTaper[pgsTypes::stLeft], pDeck->OverhangEdgeDepth[pgsTypes::stRight], (DeckOverhangTaper)pDeck->OverhangTaper[pgsTypes::stRight]);

   CComPtr<ICastingRegions> castingRegions;
   slab->get_CastingRegions(&castingRegions);
   if (!LayoutDeckCastingRegions(pBridgeDesc, castingRegions))
   {
      return false;
   }

   slab.QueryInterface(ppDeck);

   (*ppDeck)->put_Composite( VARIANT_TRUE );
   (*ppDeck)->putref_DeckBoundary(pBoundary);

   return true;
}

bool CBridgeAgentImp::LayoutDeckCastingRegions(const CBridgeDescription2* pBridgeDesc, ICastingRegions* pCastingRegions)
{
   EventIndexType castDeckEventIdx = pBridgeDesc->GetTimelineManager()->GetCastDeckEventIndex();
   ATLASSERT(castDeckEventIdx != INVALID_INDEX);
   const CTimelineEvent* pEvent = pBridgeDesc->GetTimelineManager()->GetEventByIndex(castDeckEventIdx);
   ATLASSERT(pEvent && pEvent->GetCastDeckActivity().IsEnabled());
   const CCastDeckActivity& castDeckActivity = pEvent->GetCastDeckActivity();

   pCastingRegions->put_Boundary((CastingRegionBoundary)castDeckActivity.GetDeckCastingRegionBoundary());

   const auto& vRegions = castDeckActivity.GetCastingRegions();
   IndexType nRegions = vRegions.size();
   for (IndexType regionIdx = 0; regionIdx < nRegions; regionIdx++)
   {
      const auto& region = vRegions[regionIdx];
      PierIndexType startPierIdx, endPierIdx;
      Float64 Xstart, Xend;
      IndexType sequenceIdx;
      CCastingRegion::RegionType type;
      GetDeckCastingRegionLimits(regionIdx, &startPierIdx, &Xstart, &endPierIdx, &Xend, &type, &sequenceIdx, nullptr);

      PierIDType startPierID = ::GetPierLineID(startPierIdx);
      PierIDType endPierID = ::GetPierLineID(endPierIdx);
      
      CComPtr<ICastingRegion> objRegion;
      pCastingRegions->CreateRegion(startPierID, Xstart, endPierID, Xend, nullptr/*material will be assigned later*/, &objRegion);
   }

   return true;
}

bool CBridgeAgentImp::LayoutTrafficBarriers(const CBridgeDescription2* pBridgeDesc)
{
   CComPtr<ISidewalkBarrier> lb;
   const CRailingSystem* pLeftRailingSystem  = pBridgeDesc->GetLeftRailingSystem();
   LayoutTrafficBarrier(pBridgeDesc,pLeftRailingSystem,pgsTypes::tboLeft,&lb);
   m_Bridge->putref_LeftBarrier(lb);

   CComPtr<ISidewalkBarrier> rb;
   const CRailingSystem* pRightRailingSystem = pBridgeDesc->GetRightRailingSystem();
   LayoutTrafficBarrier(pBridgeDesc,pRightRailingSystem,pgsTypes::tboRight,&rb);
   m_Bridge->putref_RightBarrier(rb);

   CComPtr<IPath> leftPath, rightPath;
   if (IsNonstructuralDeck(pBridgeDesc->GetDeckDescription()->GetDeckType()) )
   {
      CreateOverlayDeckEdgePaths(pBridgeDesc,&leftPath,&rightPath);
   }
   else
   {
      CComPtr<IBridgeDeck> deck;
      m_Bridge->get_Deck(&deck);

      CComPtr<IDeckBoundary> deckBoundary;
      deck->get_DeckBoundary(&deckBoundary);

      deckBoundary->get_EdgePath(stLeft,VARIANT_TRUE,&leftPath);
      deckBoundary->get_EdgePath(stRight,VARIANT_TRUE,&rightPath);
   }
   lb->put_Path(leftPath);
   rb->put_Path(rightPath);

   return true;
}

bool CBridgeAgentImp::LayoutTrafficBarrier(const CBridgeDescription2* pBridgeDesc,const CRailingSystem* pRailingSystem,pgsTypes::TrafficBarrierOrientation orientation,ISidewalkBarrier** ppBarrier)
{
   // Railing system object
   CComPtr<ISidewalkBarrier> railing_system;
   railing_system.CoCreateInstance(CLSID_SidewalkBarrier);

   GET_IFACE(ILibrary,pLib);
   const TrafficBarrierEntry*  pExtRailingEntry = pLib->GetTrafficBarrierEntry( pRailingSystem->strExteriorRailing.c_str() );

   // Exterior Barrier
   CComPtr<IBarrier> extBarrier;
   CreateBarrierObject(&extBarrier, pExtRailingEntry, orientation);

   railing_system->put_IsExteriorStructurallyContinuous(pExtRailingEntry->IsBarrierStructurallyContinuous() ? VARIANT_TRUE : VARIANT_FALSE);

   SidewalkPositionType swPosition = pRailingSystem->bBarriersOnTopOfSidewalk ? swpBeneathBarriers : swpBetweenBarriers;

   int barrierType = 1;
   Float64 h1,h2,w;
   CComPtr<IBarrier> intBarrier;
   if ( pRailingSystem->bUseSidewalk )
   {
      // get the sidewalk dimensions
      barrierType = 2;
      h1 = pRailingSystem->LeftDepth;
      h2 = pRailingSystem->RightDepth;
      w  = pRailingSystem->Width;

      railing_system->put_IsSidewalkStructurallyContinuous(pRailingSystem->bSidewalkStructurallyContinuous ? VARIANT_TRUE : VARIANT_FALSE);

      if ( pRailingSystem->bUseInteriorRailing )
      {
         // there is an interior railing as well
         barrierType = 3;
         const TrafficBarrierEntry* pIntRailingEntry = pLib->GetTrafficBarrierEntry( pRailingSystem->strInteriorRailing.c_str() );

         CreateBarrierObject(&intBarrier, pIntRailingEntry, orientation);

         railing_system->put_IsInteriorStructurallyContinuous(pIntRailingEntry->IsBarrierStructurallyContinuous() ? VARIANT_TRUE : VARIANT_FALSE);
      }
   }

   switch(barrierType)
   {
   case 1:
      railing_system->put_Barrier1(extBarrier,(TrafficBarrierOrientation)orientation);
      break;

   case 2:
      railing_system->put_Barrier2(extBarrier,h1,h2,w,(TrafficBarrierOrientation)orientation, swPosition);
      break;

   case 3:
      railing_system->put_Barrier3(extBarrier,h1,h2,w,(TrafficBarrierOrientation)orientation, swPosition, intBarrier);
      break;

   default:
      ATLASSERT(FALSE); // should never get here
   }


   (*ppBarrier) = railing_system;
   (*ppBarrier)->AddRef();

   return true;
}

void CBridgeAgentImp::CreateBarrierObject(IBarrier** pBarrier, const TrafficBarrierEntry*  pBarrierEntry, pgsTypes::TrafficBarrierOrientation orientation)
{
   CComPtr<IPolyShape> polyshape;
   pBarrierEntry->CreatePolyShape(orientation,&polyshape);

   CComQIPtr<IShape> pShape(polyshape);

   // box containing barrier
   CComPtr<IRect2d> bbox;
   pShape->get_BoundingBox(&bbox);

   Float64 rightEdge, leftEdge;
   bbox->get_Right(&rightEdge);
   bbox->get_Left(&leftEdge);

   // Distance from the barrier curb to the exterior face of barrier for purposes of determining
   // roadway width
   Float64 curbOffset = pBarrierEntry->GetCurbOffset();

   // Toe locations of barrier
   Float64 leftToe, rightToe;
   ComputeBarrierShapeToeLocations(pShape, &leftToe, &rightToe);

   // Dimensions of barrier depend on orientation
   Float64 extToeWid, intToeWid;
   if (orientation == pgsTypes::tboLeft )
   {
      intToeWid = rightEdge - rightToe;
      extToeWid = -(leftEdge - leftToe);
   }
   else
   {
      extToeWid = rightEdge - rightToe;
      intToeWid = -(leftEdge - leftToe);
   }

   // We have all data. Create barrier and initialize
   CComPtr<IGenericBarrier> barrier;
   barrier.CoCreateInstance(CLSID_GenericBarrier);

   barrier->Init(pShape, curbOffset, intToeWid, extToeWid);

   barrier.QueryInterface(pBarrier);

   CComPtr<IMaterial> material;
   (*pBarrier)->get_Material(&material);

   IntervalIndexType installRailingSystemIntervalIdx = m_IntervalManager.GetInstallRailingSystemInterval();
   IntervalIndexType nIntervals = m_IntervalManager.GetIntervalCount();
   for ( IntervalIndexType intervalIdx = 0; intervalIdx < nIntervals; intervalIdx++ )
   {
      Float64 E(0), D(0);
      if ( installRailingSystemIntervalIdx < intervalIdx )
      {
         E = GetRailingSystemEc(orientation,intervalIdx);
         D = GetRailingSystemWeightDensity(orientation,intervalIdx);
      }

      material->put_E(intervalIdx,E);
      material->put_Density(intervalIdx,D);
   }
}

HRESULT CBridgeAgentImp::GetSuperstructureMember(const CGirderKey& girderKey,ISuperstructureMember* *ssmbr) const
{
   VALIDATE(BRIDGE);
   return ::GetSuperstructureMember(m_Bridge,girderKey,ssmbr);
}

HRESULT CBridgeAgentImp::GetSegment(const CSegmentKey& segmentKeyOrig,ISuperstructureMemberSegment** segment) const
{
   VALIDATE(BRIDGE);

   // keep girder in bounds
   GirderIndexType gdrIdx = min(segmentKeyOrig.girderIndex, this->GetGirderCount(segmentKeyOrig.groupIndex)-1);
   CSegmentKey segmentKey(segmentKeyOrig.groupIndex, gdrIdx, segmentKeyOrig.segmentIndex);

   return ::GetSegment(m_Bridge,segmentKey,segment);
}

HRESULT CBridgeAgentImp::GetGirder(const CSegmentKey& segmentKeyOrig,IPrecastGirder** girder) const
{
   VALIDATE(BRIDGE);

   // keep girder in bounds
   GirderIndexType gdrIdx = min(segmentKeyOrig.girderIndex, this->GetGirderCount(segmentKeyOrig.groupIndex)-1);
   CSegmentKey segmentKey(segmentKeyOrig.groupIndex, gdrIdx, segmentKeyOrig.segmentIndex);

   return ::GetGirder(m_Bridge,segmentKey,girder);
}

HRESULT CBridgeAgentImp::GetGirder(const pgsPointOfInterest& poi,IPrecastGirder** girder) const
{
   return GetGirder(poi.GetSegmentKey(),girder);
}

void CBridgeAgentImp::LayoutDeckRebar(const CDeckDescription2* pDeck,IBridgeDeck* deck)
{
   const CDeckRebarData& rebar_data = pDeck->DeckRebarData;

   CComPtr<IBridgeDeckRebarLayout> rebar_layout;
   rebar_layout.CoCreateInstance(CLSID_BridgeDeckRebarLayout);
   deck->putref_RebarLayout(rebar_layout);
   rebar_layout->putref_Bridge(m_Bridge);
   rebar_layout->putref_EffectiveFlangeWidthTool(m_EffFlangeWidthTool);

   Float64 deck_height;
   deck->get_GrossDepth(&deck_height);

   // Get the stage where the rebar is first introducted into the system.
   // Technically, the rebar is first introduced to the system after girder erection and before the deck
   // concrete is cast, however the rebar isn't performing any structural function
   // until the concrete is cured
   IntervalIndexType compositeDeckIntervalIdx = m_IntervalManager.GetFirstCompositeDeckInterval();

   // Create a rebar factory. This does the work of creating rebar objects
   CComPtr<IRebarFactory> rebar_factory;
   rebar_factory.CoCreateInstance(CLSID_RebarFactory);

   // Rebar factory needs a unit server object for units conversion
   CComPtr<IUnitServer> unitServer;
   unitServer.CoCreateInstance(CLSID_UnitServer);
   HRESULT hr = ConfigureUnitServer(unitServer);
   ATLASSERT(SUCCEEDED(hr));

   CComPtr<IUnitConvert> unit_convert;
   unitServer->get_UnitConvert(&unit_convert);

   // First layout rebar that runs the full length of the deck
   CComPtr<IBridgeDeckRebarLayoutItem> deck_rebar_layout_item;
   deck_rebar_layout_item.CoCreateInstance(CLSID_BridgeDeckRebarLayoutItem);
   deck_rebar_layout_item->putref_Bridge(m_Bridge);
   rebar_layout->Add(deck_rebar_layout_item);

   // Top Mat - Bars
   if ( rebar_data.TopRebarSize != WBFL::Materials::Rebar::Size::bsNone )
   {
      // create the rebar object
      BarSize       matSize  = GetBarSize(rebar_data.TopRebarSize);
      MaterialSpec  matSpec  = GetRebarSpecification(rebar_data.TopRebarType);
      RebarGrade    matGrade = GetRebarGrade(rebar_data.TopRebarGrade);

      CComPtr<IRebar> rebar;
      rebar_factory->CreateRebar(matSpec,matGrade,matSize,unit_convert,compositeDeckIntervalIdx,&rebar);

      Float64 db;
      rebar->get_NominalDiameter(&db);

      // create the rebar pattern (definition of rebar in the cross section)
      CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
      rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

      // Locate rebar from the bottom of the deck
      Float64 Y = deck_height - rebar_data.TopCover - db/2;

      // create the rebar pattern
      rebar_pattern->putref_Rebar(rebar);
      rebar_pattern->putref_RebarLayoutItem(deck_rebar_layout_item);
      rebar_pattern->put_Spacing( rebar_data.TopSpacing );
      rebar_pattern->put_Location( Y );
      rebar_pattern->put_IsLumped(VARIANT_FALSE);

      // add this pattern to the layout
      deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
   }

   // Top Mat - Lump Sum
   if ( !IsZero(rebar_data.TopLumpSum) )
   {
      MaterialSpec  matSpec  = GetRebarSpecification(rebar_data.TopRebarType);
      RebarGrade    matGrade = GetRebarGrade(rebar_data.TopRebarGrade);

      // create a dummy #3 bar, then change the diameter and bar area to match
      // the lump sum bar
      CComPtr<IRebar> rebar;
      rebar_factory->CreateRebar(matSpec,matGrade,bs3,unit_convert,compositeDeckIntervalIdx,&rebar);
      rebar->put_NominalDiameter(0.0);
      rebar->put_NominalArea(rebar_data.TopLumpSum);

      Float64 Y = deck_height - rebar_data.TopCover;

      // create the rebar pattern (definition of rebar in the cross section)
      CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
      rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

      // create the rebar pattern
      rebar_pattern->putref_Rebar(rebar);
      rebar_pattern->putref_RebarLayoutItem(deck_rebar_layout_item);
      rebar_pattern->put_Spacing( 0.0 );
      rebar_pattern->put_Location( Y );
      rebar_pattern->put_IsLumped(VARIANT_TRUE);

      // add this pattern to the layout
      deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
   }

   // Bottom Mat - Rebar
   if ( pDeck->GetDeckType() != pgsTypes::sdtCompositeSIP )
   {
      if ( rebar_data.BottomRebarSize != WBFL::Materials::Rebar::Size::bsNone )
      {
         // create the rebar object
         BarSize       matSize  = GetBarSize(rebar_data.BottomRebarSize);
         MaterialSpec  matSpec  = GetRebarSpecification(rebar_data.BottomRebarType);
         RebarGrade    matGrade = GetRebarGrade(rebar_data.BottomRebarGrade);

         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,matSize,unit_convert,compositeDeckIntervalIdx,&rebar);

         Float64 db;
         rebar->get_NominalDiameter(&db);

         // create the rebar pattern (definition of rebar in the cross section)
         CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
         rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

         // Locate rebar from the bottom of the deck
         Float64 Y = rebar_data.BottomCover + db/2;

         // create the rebar pattern
         rebar_pattern->putref_Rebar(rebar);
         rebar_pattern->putref_RebarLayoutItem(deck_rebar_layout_item);
         rebar_pattern->put_Spacing( rebar_data.BottomSpacing );
         rebar_pattern->put_Location( Y );
         rebar_pattern->put_IsLumped(VARIANT_FALSE);

         // add this pattern to the layout
         deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
      }

      // Bottom Mat - Lump Sum
      if ( !IsZero(rebar_data.BottomLumpSum) )
      {
         MaterialSpec  matSpec  = GetRebarSpecification(rebar_data.BottomRebarType);
         RebarGrade    matGrade = GetRebarGrade(rebar_data.BottomRebarGrade);

         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,bs3,unit_convert,compositeDeckIntervalIdx,&rebar);
         rebar->put_NominalDiameter(0.0);
         rebar->put_NominalArea(rebar_data.BottomLumpSum);

         Float64 Y = rebar_data.BottomCover;

         // create the rebar pattern (definition of rebar in the cross section)
         CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
         rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

         // create the rebar pattern
         rebar_pattern->putref_Rebar(rebar);
         rebar_pattern->putref_RebarLayoutItem(deck_rebar_layout_item);
         rebar_pattern->put_Spacing( 0.0 );
         rebar_pattern->put_Location( Y );
         rebar_pattern->put_IsLumped(VARIANT_TRUE);

         // add this pattern to the layout
         deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
      }
   }

   // Negative moment rebar over piers
   std::vector<CDeckRebarData::NegMomentRebarData>::const_iterator iter(rebar_data.NegMomentRebar.begin());
   std::vector<CDeckRebarData::NegMomentRebarData>::const_iterator end(rebar_data.NegMomentRebar.end());
   for ( ; iter != end; iter++ )
   {
      const CDeckRebarData::NegMomentRebarData& nm_rebar_data = *iter;

      CComPtr<INegativeMomentBridgeDeckRebarLayoutItem> nm_deck_rebar_layout_item;
      nm_deck_rebar_layout_item.CoCreateInstance(CLSID_NegativeMomentBridgeDeckRebarLayoutItem);
      nm_deck_rebar_layout_item->putref_Bridge(m_Bridge);
      rebar_layout->Add(nm_deck_rebar_layout_item);

      // negative moment rebar needs to be associed with a pier in the generic bridge model
      // association is done by pier ID. The generic bridge model Pier ID is the same as
      // its PierLine ID.
      nm_deck_rebar_layout_item->put_PierID( ::GetPierLineID(nm_rebar_data.PierIdx) );
      nm_deck_rebar_layout_item->put_LeftCutoff(  nm_rebar_data.LeftCutoff );
      nm_deck_rebar_layout_item->put_RightCutoff( nm_rebar_data.RightCutoff );

      if ( nm_rebar_data.RebarSize != WBFL::Materials::Rebar::Size::bsNone )
      {
         // Rebar
         BarSize       matSize  = GetBarSize(nm_rebar_data.RebarSize);
         MaterialSpec  matSpec  = GetRebarSpecification(nm_rebar_data.RebarType);
         RebarGrade    matGrade = GetRebarGrade(nm_rebar_data.RebarGrade);

         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,matSize,unit_convert,compositeDeckIntervalIdx,&rebar);

         Float64 db;
         rebar->get_NominalDiameter(&db);

         // create the rebar pattern (definition of rebar in the cross section)
         CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
         rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

         // Locate rebar from the bottom of the deck
         Float64 Y;
         if ( nm_rebar_data.Mat == CDeckRebarData::TopMat )
         {
            Y = deck_height - rebar_data.TopCover - db/2;
         }
         else
         {
            Y = rebar_data.BottomCover + db/2;
         }

         // create the rebar pattern
         rebar_pattern->putref_Rebar(rebar);
         rebar_pattern->putref_RebarLayoutItem(nm_deck_rebar_layout_item);
         rebar_pattern->put_Spacing( nm_rebar_data.Spacing );
         rebar_pattern->put_Location( Y );
         rebar_pattern->put_IsLumped(VARIANT_FALSE);

         // add this pattern to the layout
         nm_deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
      }

      // Lump Sum
      if ( !IsZero(nm_rebar_data.LumpSum) )
      {
         MaterialSpec  matSpec  = GetRebarSpecification(nm_rebar_data.RebarType);
         RebarGrade    matGrade = GetRebarGrade(nm_rebar_data.RebarGrade);

         // create a dummy #3 bar, then change the diameter and bar area to match
         // the lump sum bar
         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,bs3,unit_convert,compositeDeckIntervalIdx,&rebar);
         rebar->put_NominalDiameter(0.0);
         rebar->put_NominalArea(nm_rebar_data.LumpSum);

         Float64 Y;
         if ( nm_rebar_data.Mat == CDeckRebarData::TopMat )
         {
            Y = deck_height - rebar_data.TopCover;
         }
         else
         {
            Y = rebar_data.BottomCover;
         }

         // create the rebar pattern (definition of rebar in the cross section)
         CComPtr<IBridgeDeckRebarPattern> rebar_pattern;
         rebar_pattern.CoCreateInstance(CLSID_BridgeDeckRebarPattern);

         // create the rebar pattern
         rebar_pattern->putref_Rebar(rebar);
         rebar_pattern->putref_RebarLayoutItem(nm_deck_rebar_layout_item);
         rebar_pattern->put_Spacing( 0.0 );
         rebar_pattern->put_Location( Y );
         rebar_pattern->put_IsLumped(VARIANT_TRUE);

         // add this pattern to the layout
         nm_deck_rebar_layout_item->AddRebarPattern(rebar_pattern);
      }
   }
}

void CBridgeAgentImp::LayoutSegmentRebar(const CSegmentKey& segmentKey)
{
   // Get the rebar input data
   GET_IFACE(IBridgeDescription,pIBridgeDesc);
   const CPrecastSegmentData* pSegment = pIBridgeDesc->GetPrecastSegmentData(segmentKey);
   const CLongitudinalRebarData& rebar_data = pSegment->LongitudinalRebarData;

   GET_IFACE_NOCHECK(IEAFStatusCenter,pStatusCenter);

   const std::vector<CLongitudinalRebarData::RebarRow>& rebar_rows = rebar_data.RebarRows;
   if ( 0 < rebar_rows.size() )
   {
      // Get the stage where the rebar is first introducted into the system.
      // Technically, the rebar is first introduced to the system when the segment
      // concrete is cast, however the rebar isn't doing anything structural
      // until the concrete is cured and the prestressing is released
      IntervalIndexType releaseIntervalIdx = m_IntervalManager.GetPrestressReleaseInterval(segmentKey);

      // Get the PrecastGirder object that will create the rebar model in
      // Given the basic input, this guy will compute the actual coordinates of
      // rebar at any cross section along the segment
      CComPtr<IPrecastGirder> girder;
      GetGirder(segmentKey,&girder);

      CComPtr<ISuperstructureMemberSegment> segment;
      girder->get_SuperstructureMemberSegment(&segment);

      Float64 segment_length = GetSegmentLength(segmentKey);
      Float64 startEndDist = GetSegmentStartEndDistance(segmentKey);
      Float64 endEndDist   = GetSegmentEndEndDistance(segmentKey);

      CComPtr<IRebarLayout> rebar_layout;
      girder->get_RebarLayout(&rebar_layout);

      GET_IFACE(ILongitudinalRebar,pLongRebar);
      std::_tstring strRebarName = pLongRebar->GetSegmentLongitudinalRebarMaterial(segmentKey);
      
      WBFL::Materials::Rebar::Grade grade;
      WBFL::Materials::Rebar::Type type;
      pLongRebar->GetSegmentLongitudinalRebarMaterial(segmentKey,type,grade);

      MaterialSpec matSpec = GetRebarSpecification(type);
      RebarGrade matGrade  = GetRebarGrade(grade);

      CComPtr<IRebarFactory> rebar_factory;
      rebar_factory.CoCreateInstance(CLSID_RebarFactory);

      CComPtr<IUnitServer> unitServer;
      unitServer.CoCreateInstance(CLSID_UnitServer);
      HRESULT hr = ConfigureUnitServer(unitServer);
      ATLASSERT(SUCCEEDED(hr));

      CComPtr<IUnitConvert> unit_convert;
      unitServer->get_UnitConvert(&unit_convert);

      pgsTypes::ConcreteType concreteType = GetSegmentConcreteType(segmentKey);

      // need this for clear spacing validation below
      Float64 max_aggregate_size = GetSegmentMaxAggrSize(segmentKey);
      Float64 fiber_length = GetSegmentConcreteFiberLength(segmentKey);

      pgsTypes::SegmentVariationType segmentVariation = pSegment->GetVariationType();

      IndexType idx = 0;
      for (const auto& info : rebar_rows)
      {
         Float64 start(0), end(0);

         if ( !info.GetRebarStartEnd(segment_length, &start, &end) )
         {
            continue; // this bar doesn't go on this segment
         }

         BarSize bar_size = GetBarSize(info.BarSize);
         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,bar_size,unit_convert,releaseIntervalIdx,&rebar);

         Float64 db;
         rebar->get_NominalDiameter(&db);

#pragma Reminder("UPDATE - this be a spec check")
         // validate bar spacing within the row
         // LRFD 5.10.3.1.2 - clear distance between parallel bars in a layer shall not be less than:
         // * nominal diameter of bar
         // * 1.33 times the maximum size of the coarse aggregate
         // * 1.0 inch
         // * 1.0 times fiber length for PCI UHPC
         // clear spacing is bar spacing minus nominal diameter of bar
         if ( 1 < info.NumberOfBars ) // only have to validate spacing between bars if there is more than one bar
         {
            Float64 clear = info.BarSpacing - db;
            if ( clear < db )
            {
               std::_tostringstream os;
               os << SEGMENT_LABEL(segmentKey)
                  << _T(": Clearance between longitudinal bars in row ") << LABEL_INDEX(idx) << _T(" is less than the nominal diameter of the bar (See LRFD 5.10.3.1.2)") << std::endl;

               pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(segmentKey, GIRDERDLG_PAGE_LONGREBAR, m_StatusGroupID, m_scidGirderDescriptionWarning, os.str().c_str()));
            }
            else if ( clear < 1.33*max_aggregate_size )
            {
               std::_tostringstream os;
               os << SEGMENT_LABEL(segmentKey)
                  << _T(": Clearance between longitudinal bars in row ") << LABEL_INDEX(idx) << _T(" is less than 1.33 times the maximum size of the coarse aggregate (See LRFD 5.10.3.1.2)") << std::endl;

               pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(segmentKey, GIRDERDLG_PAGE_LONGREBAR, m_StatusGroupID, m_scidGirderDescriptionWarning, os.str().c_str()));
            }
            else if ( clear < WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Inch) )
            {
               std::_tostringstream os;
               os << SEGMENT_LABEL(segmentKey)
                  << _T(": Clearance between longitudinal bars in row ") << LABEL_INDEX(idx) << _T(" is less than 1.0 inch (See LRFD 5.10.3.1.2)") << std::endl;

               pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(segmentKey, GIRDERDLG_PAGE_LONGREBAR, m_StatusGroupID, m_scidGirderDescriptionWarning, os.str().c_str()));
            }
            else if (concreteType == pgsTypes::PCI_UHPC && clear < 1.0*fiber_length)
            {
               std::_tostringstream os;
               os << SEGMENT_LABEL(segmentKey)
                  << _T(": Clearance between longitudinal bars in row ") << LABEL_INDEX(idx) << _T(" is less than the fiber length (See PCI UHPC SDG E.10.2)") << std::endl;

               pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(segmentKey, GIRDERDLG_PAGE_LONGREBAR, m_StatusGroupID, m_scidGirderDescriptionWarning, os.str().c_str()));
            }
         }

         // break the bar into segments. Bar is modeled as straight except for bars that are
         // referenced from the bottom of the segment and the segment has a linear or parabolic profile
         std::vector<std::pair<Float64,Float64>> vBarSegments;
         if ( segmentVariation == pgsTypes::svtLinear && info.Face == pgsTypes::BottomFace )
         {
            // if the segment has a linear variation and the bar is referenced from the bottom
            // of the girder, make it follow the bottom of the girder.
            Float64 L1 = pSegment->GetVariationLength(pgsTypes::sztLeftPrismatic) - startEndDist;
            L1 = (L1 < 0 ? 0 : L1);
            Float64 L3 = pSegment->GetVariationLength(pgsTypes::sztRightPrismatic) - endEndDist;
            L3 = (L3 < 0 ? 0 : L3);
            Float64 L2 = segment_length - L1 - L3;

            Float64 s1 = (start < L1 ? start : -1);
            Float64 e1 = (end   < L1 ? end   : L1);

            Float64 s2 = (start < L1 ? L1 : (start < (L1+L2) ? start : -1));
            Float64 e2 = (end   < L1 ? -1 : (end   < (L1+L2) ? end   : L1+L2));

            Float64 s3 = (start < (L1+L2) ? L1+L2 : start);
            Float64 e3 = (end   < (L1+L2) ? -1    : end);

            if ( 0 <= s1 && 0 <= e1 && !IsEqual(s1,e1)  )
            {
               vBarSegments.emplace_back(s1,e1);
            }

            if ( 0 <= s2 && 0 <= e2 && !IsEqual(s2,e2) )
            {
               vBarSegments.emplace_back(s2,e2);
            }

            if ( 0 <= s3 && 0 <= e3 && !IsEqual(s3,e3)  )
            {
               vBarSegments.emplace_back(s3,e3);
            }
         }
         else if ( segmentVariation == pgsTypes::svtDoubleLinear && info.Face == pgsTypes::BottomFace )
         {
            // if the segment has a double linear variation and the bar is referenced from the bottom
            // of the girder, make it follow the bottom of the girder.
            Float64 L1 = pSegment->GetVariationLength(pgsTypes::sztLeftPrismatic) - startEndDist;
            Float64 L2 = pSegment->GetVariationLength(pgsTypes::sztLeftTapered);
            Float64 L4 = pSegment->GetVariationLength(pgsTypes::sztRightTapered);
            Float64 L5 = pSegment->GetVariationLength(pgsTypes::sztRightPrismatic) - endEndDist;
            L1 = (L1 < 0 ? 0 : L1);
            L5 = (L5 < 0 ? 0 : L5);
            if ( IsZero(L1) )
            {
               L2 = Max(0.0,L2-startEndDist);
            }

            if ( IsZero(L5) )
            {
               L4 = Max(0.0,L4-endEndDist);
            }

            Float64 L3 = segment_length - L1 - L2 - L4 - L5;

            Float64 s1 = (start < L1 ? start : -1);
            Float64 e1 = (end   < L1 ? end   : L1);

            Float64 s2 = (start < L1 ? L1 : (start < (L1+L2) ? start : -1));
            Float64 e2 = (end   < L1 ? -1 : (end   < (L1+L2) ? end   : L1+L2));

            Float64 s3 = (start < (L1+L2) ? L1+L2 : (start < (L1+L2+L3) ? start : -1));
            Float64 e3 = (end   < (L1+L2) ? -1    : (end   < (L1+L2+L3) ? end   : (L1+L2+L3)));

            Float64 s4 = (start < (L1+L2+L3) ? (L1+L2+L3) : (start < (L1+L2+L3+L4) ? start : -1));
            Float64 e4 = (end   < (L1+L2+L3) ? -1         : (end   < (L1+L2+L3+L4) ? end   : (L1+L2+L3+L4)));

            Float64 s5 = (start < (L1+L2+L3+L4) ? (L1+L2+L3+L4) : start);
            Float64 e5 = (end   < (L1+L2+L3+L4) ? -1            : end);

            if ( 0 <= s1 && 0 <= e1 && !IsEqual(s1,e1)  )
            {
               vBarSegments.emplace_back(s1,e1);
            }

            if ( 0 <= s2 && 0 <= e2 && !IsEqual(s2,e2)  )
            {
               vBarSegments.emplace_back(s2,e2);
            }

            if ( 0 <= s3 && 0 <= e3 && !IsEqual(s3,e3)  )
            {
               vBarSegments.emplace_back(s3,e3);
            }

            if ( 0 <= s4 && 0 <= e4 && !IsEqual(s4,e4)  )
            {
               vBarSegments.emplace_back(s4,e4);
            }

            if ( 0 <= s5 && 0 <= e5 && !IsEqual(s5,e5)  )
            {
               vBarSegments.emplace_back(s5,e5);
            }
         }
         else
         {
            vBarSegments.emplace_back(start,end);
         }

         std::vector<std::pair<Float64, Float64>>::iterator barSegmentIterBegin(vBarSegments.begin());
         std::vector<std::pair<Float64, Float64>>::iterator barSegmentIter(vBarSegments.begin());
         std::vector<std::pair<Float64,Float64>>::iterator barSegmentIterEnd(vBarSegments.end());
         for ( ; barSegmentIter != barSegmentIterEnd; barSegmentIter++ )
         {
            Float64 startLayout = barSegmentIter->first;
            Float64 endLayout = barSegmentIter->second;

            CComPtr<IFixedLengthRebarLayoutItem> fixedlength_layout_item;
            hr = fixedlength_layout_item.CoCreateInstance(CLSID_FixedLengthRebarLayoutItem);

            fixedlength_layout_item->put_Start(startLayout);
            fixedlength_layout_item->put_End(endLayout);

            CComPtr<IRebarRowFacePattern> row_pattern;
            row_pattern.CoCreateInstance(CLSID_RebarRowFacePattern);
            row_pattern->putref_Segment(segment);
            row_pattern->putref_Rebar(rebar);
            row_pattern->put_Face((FaceType)info.Face);
            row_pattern->put_Offset(info.Cover + db / 2);
            row_pattern->put_Count(info.NumberOfBars);
            row_pattern->put_Spacing(info.BarSpacing);
            row_pattern->put_Orientation(rroHCenter);

            // we will put a dummy 90 degree hook on extended bars
            // extended bars are assumed to be fully developed at all locations in the segment
            // extended bars are typically used in the girders of continuous "no deck" bridges for negative moment caapcity
            if (barSegmentIter == barSegmentIterBegin && info.IsLeftEndExtended())
            {
               row_pattern->put_Hook(qcbLeft, ht90);
            }

            if ((barSegmentIter + 1) == barSegmentIterEnd && info.IsRightEndExtended())
            {
               row_pattern->put_Hook(qcbRight, ht90);
            }

            fixedlength_layout_item->AddRebarPattern(row_pattern);

            rebar_layout->Add(fixedlength_layout_item);

            idx++;
         }
      }
   }
}

void CBridgeAgentImp::LayoutClosureJointRebar(const CClosureKey& closureKey)
{
   // Get the rebar input data
   GET_IFACE(IBridgeDescription,pIBridgeDesc);
   const CClosureJointData* pClosure = pIBridgeDesc->GetClosureJointData(closureKey);
   const CLongitudinalRebarData& rebar_data = pClosure->GetRebar();

   // If there aren't any rows of rebar data defined for this segment,
   // leave now
   const std::vector<CLongitudinalRebarData::RebarRow>& rebar_rows = rebar_data.RebarRows;
   if ( rebar_rows.size() == 0 )
   {
      return;
   }

   GET_IFACE_NOCHECK(IEAFStatusCenter, pStatusCenter);

   // Get the stage where the rebar is first introducted into the system.
   // Technically, the rebar is first introduced to the system when the closure joint
   // concrete is cast, however the rebar isn't doing anything structural
   // until the concrete is cured
   IntervalIndexType compositeClosureIntervalIdx = GetCompositeClosureJointInterval(closureKey);

   // Get the keys for the segments on either side of the closure
   CSegmentKey prevSegmentKey(pClosure->GetLeftSegment()->GetSegmentKey());
   CSegmentKey nextSegmentKey(pClosure->GetRightSegment()->GetSegmentKey());

   // Get the PrecastGirder object that will create the rebar model in
   // Given the basic input, this guy will compute the actual coordinates of
   // rebar at any cross section along the segment
   CComPtr<IPrecastGirder> girder;
   GetGirder(prevSegmentKey,&girder);

   CComPtr<IRebarLayout> rebar_layout;
   girder->get_ClosureJointRebarLayout(&rebar_layout);

   // Gather some information for layout of the rebar along the length of the
   // girder and within the girder cross section
   Float64 closure_length = GetClosureJointLength(closureKey);
   Float64 segment_length = GetSegmentLength(prevSegmentKey);
   pgsPointOfInterest startPoi(prevSegmentKey,segment_length);
   pgsPointOfInterest endPoi(nextSegmentKey,0,0);

   // Get the start and end closure height
   // Since we are in the process of validating the bridge model
   // we can't use the normal section properties interface (recursion would result).
   // The technique that will be used here will be to get the bounding box of
   // the segment shape and compute the height based on its top and bottom elevation

   // (1) get shape
   CComPtr<IShape> startShape, endShape;
   GetSegmentShapeDirect(startPoi,&startShape);
   GetSegmentShapeDirect(endPoi,  &endShape);

   // (2) get bounding box
   CComPtr<IRect2d> bbStart, bbEnd;
   startShape->get_BoundingBox(&bbStart);
   endShape->get_BoundingBox(&bbEnd);

   // (3) compute height of segment
   Float64 HgStart, HgEnd;
   bbStart->get_Height(&HgStart);
   bbEnd->get_Height(&HgEnd);

   // Get some basic information about the rebar so we can build a rebar material object
   // We need to map PGSuper data into WBFLGenericBridge data
   MaterialSpec matSpec  = GetRebarSpecification(rebar_data.BarType);
   RebarGrade   matGrade = GetRebarGrade(rebar_data.BarGrade);

   // Create a rebar factory. This does the work of creating rebar objects
   CComPtr<IRebarFactory> rebar_factory;
   rebar_factory.CoCreateInstance(CLSID_RebarFactory);

   // Need a unit server object for units conversion
   CComPtr<IUnitServer> unitServer;
   unitServer.CoCreateInstance(CLSID_UnitServer);
   HRESULT hr = ConfigureUnitServer(unitServer);
   ATLASSERT(SUCCEEDED(hr));

   CComPtr<IUnitConvert> unit_convert;
   unitServer->get_UnitConvert(&unit_convert);

   IndexType nRows = rebar_rows.size();
   for ( IndexType idx = 0; idx < nRows; idx++ )
   {
      // get the data for this row
      const CLongitudinalRebarData::RebarRow& info = rebar_rows[idx];

      // if there are bars in this row, and the bars have size, define
      // the rebar pattern for this row. Rebar pattern is the definition of the
      // rebar within the cross section
      if ( info.BarSize != WBFL::Materials::Rebar::Size::bsNone && 0 < info.NumberOfBars )
      {
         CComPtr<IFixedLengthRebarLayoutItem> fixed_layout_item;
         fixed_layout_item.CoCreateInstance(CLSID_FixedLengthRebarLayoutItem);
         ATLASSERT(fixed_layout_item);

         fixed_layout_item->put_Start(segment_length);
         fixed_layout_item->put_End(segment_length + closure_length);

         CComQIPtr<IRebarLayoutItem> rebar_layout_item(fixed_layout_item);

         // Create the rebar object
         BarSize bar_size = GetBarSize(info.BarSize);
         CComPtr<IRebar> rebar;
         rebar_factory->CreateRebar(matSpec,matGrade,bar_size,unit_convert,compositeClosureIntervalIdx,&rebar);

         Float64 db;
         rebar->get_NominalDiameter(&db);

         // create the rebar pattern (definition of rebar in the cross section)
         CComPtr<IRebarRowPattern> row_pattern;
         row_pattern.CoCreateInstance(CLSID_RebarRowPattern);

         // Locate the rebar in Girder Section Coordinates
         // (0,0) is at the top of the girder so Y is measured
         // down from the top
         Float64 yStart, yEnd;
         if ( info.Face == pgsTypes::TopFace )
         {
            yStart = -(info.Cover + db/2);
            yEnd   = yStart;
         }
         else
         {
            yStart = -(HgStart - info.Cover - db/2);
            yEnd   = -(HgEnd   - info.Cover - db/2);
         }

         if (yStart < -HgStart || yEnd < -HgEnd)
         {
            std::_tostringstream os;
            os << CLOSURE_LABEL(closureKey)
               << _T(": bars in row ") << LABEL_INDEX(idx) << _T(" are outside of the girder section. These bars will be ignored.") << std::endl;

            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(closureKey, GIRDERDLG_PAGE_LONGREBAR, m_StatusGroupID, m_scidGirderDescriptionWarning, os.str().c_str()));

            continue;
         }

         CComPtr<IPoint2d> startAnchor;
         startAnchor.CoCreateInstance(CLSID_Point2d);
         startAnchor->Move(0,yStart);

         CComPtr<IPoint2d> endAnchor;
         endAnchor.CoCreateInstance(CLSID_Point2d);
         endAnchor->Move(0,yEnd);

         // create the rebar pattern
         row_pattern->putref_Rebar(rebar);
         row_pattern->put_AnchorPoint(etStart, startAnchor);
         row_pattern->put_AnchorPoint(etEnd,   endAnchor);
         row_pattern->put_Count( info.NumberOfBars );
         row_pattern->put_Spacing( info.BarSpacing );
         row_pattern->put_Orientation( rroHCenter );

         // When computing the development length, hooked bars are considered completely anchored.... use 90deg hook, but the actual hook type is
         // not important. A better model may be a lap splice
         row_pattern->put_Hook(qcbLeft, info.bExtendedLeft ? ht90 : htNone);
         row_pattern->put_Hook(qcbRight, info.bExtendedRight ? ht90 : htNone);

         // add this pattern to the layout
         rebar_layout_item->AddRebarPattern(row_pattern);
      
         rebar_layout->Add(rebar_layout_item);
      }
   }
}

void CBridgeAgentImp::GetSegmentShapeDirect(const pgsPointOfInterest& poi,IShape** ppShape) const
{
   // This gets the segment shape while bypassing bridge model validation
   // This method is used to get a segment shape during validation where calling into
   // the public facing methods causes recursion

   // The primary shape is in Bridge Section Coordinates
   CComPtr<ISection> section;

   const CSegmentKey& segmentKey = poi.GetSegmentKey();
   CComPtr<ISuperstructureMemberSegment> segment;
   GetSegment(segmentKey,&segment);

   SectionBias sectionBias = GetSectionBias(poi);
   Float64 Xs = poi.GetDistFromStart();
   segment->get_GirderShape(Xs,sectionBias,cstGirder,ppShape);
}

RebarGrade CBridgeAgentImp::GetRebarGrade(WBFL::Materials::Rebar::Grade grade) const
{
   RebarGrade matGrade;
   switch(grade)
   {
   case WBFL::Materials::Rebar::Grade40: matGrade = Grade40; break;
   case WBFL::Materials::Rebar::Grade::Grade60: matGrade = Grade60; break;
   case WBFL::Materials::Rebar::Grade75: matGrade = Grade75; break;
   case WBFL::Materials::Rebar::Grade80: matGrade = Grade80; break;
   case WBFL::Materials::Rebar::Grade100: matGrade = Grade100; break;
   default:
      ATLASSERT(false);
   }

#if defined _DEBUG
      if ( matGrade == Grade100 )
      {
         ATLASSERT(WBFL::LRFD::BDSManager::Edition::SixthEditionWith2013Interims <= WBFL::LRFD::BDSManager::GetEdition());
      }
#endif

   return matGrade;
}

MaterialSpec CBridgeAgentImp::GetRebarSpecification(WBFL::Materials::Rebar::Type type) const
{
   return (type == WBFL::Materials::Rebar::Type::A615 ? msA615 : (type == WBFL::Materials::Rebar::Type::A706 ? msA706 : msA1035));
}

BarSize CBridgeAgentImp::GetBarSize(WBFL::Materials::Rebar::Size size) const
{
   switch(size)
   {
   case WBFL::Materials::Rebar::Size::bs3:  return bs3;
   case WBFL::Materials::Rebar::Size::bs4:  return bs4;
   case WBFL::Materials::Rebar::Size::bs5:  return bs5;
   case WBFL::Materials::Rebar::Size::bs6:  return bs6;
   case WBFL::Materials::Rebar::Size::bs7:  return bs7;
   case WBFL::Materials::Rebar::Size::bs8:  return bs8;
   case WBFL::Materials::Rebar::Size::bs9:  return bs9;
   case WBFL::Materials::Rebar::Size::bs10: return bs10;
   case WBFL::Materials::Rebar::Size::bs11: return bs11;
   case WBFL::Materials::Rebar::Size::bs14: return bs14;
   case WBFL::Materials::Rebar::Size::bs18: return bs18;
   default:
      ATLASSERT(false); // should not get here
   }
   
   ATLASSERT(false); // should not get here
   return bs3;
}

bool CBridgeAgentImp::CreateTendons(const CPrecastSegmentData* pSegment, ISuperstructureMemberSegment* pSSMbrSegment, ITendonCollection** ppTendons) const
{
   const CSegmentPTData* pPTData = &(pSegment->Tendons);
   DuctIndexType nDucts = pPTData->GetDuctCount();
   if (nDucts == 0)
   {
      return false;
   }

   const CTimelineManager* pTimelineMgr = pSegment->GetGirder()->GetGirderGroup()->GetBridgeDescription()->GetTimelineManager();

   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   const CSegmentKey& segmentKey(pSegment->GetSegmentKey());

   for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
   {
      const auto* pDuctData = pPTData->GetDuct(ductIdx);
      CComPtr<ITendonCollection> webTendons;
      if (pDuctData->DuctGeometryType == CSegmentDuctData::Parabolic)
      {
         CreateParabolicTendon(segmentKey, ductIdx, pSSMbrSegment, pDuctData, &webTendons);
      }
      else
      {
         ATLASSERT(pDuctData->DuctGeometryType == CSegmentDuctData::Linear); // fired? is there a new duct type
         CreateLinearTendon(segmentKey, ductIdx, pSSMbrSegment, pDuctData, &webTendons);
      }

      // create tendon material
      IntervalIndexType stressTendonIntervalIdx = m_IntervalManager.GetStressSegmentTendonInterval(segmentKey);
      CComPtr<IPrestressingStrand> tendonMaterial;
      tendonMaterial.CoCreateInstance(CLSID_PrestressingStrand);
      tendonMaterial->put_Name(CComBSTR(pPTData->m_pStrand->GetName().c_str()));
      tendonMaterial->put_Grade((StrandGrade)pPTData->m_pStrand->GetGrade());
      tendonMaterial->put_Type((StrandMaterialType)pPTData->m_pStrand->GetType());
      tendonMaterial->put_Size((StrandSize)pPTData->m_pStrand->GetSize());

      // the tendons aren't part of the cross section when then are installed because
      // they are not yet grouted. assume the tendons are grouted into the section
      // in the interval that follows the interval when they are installed
      // that is why there is a +1 
      tendonMaterial->put_InstallationStage(stressTendonIntervalIdx + 1);

      DuctIndexType nTendons;
      webTendons->get_Count(&nTendons);
      ATLASSERT(nTendons != 0); // should equal number of webs
      for (DuctIndexType tendonIdx = 0; tendonIdx < nTendons; tendonIdx++)
      {
         CComPtr<ITendon> tendon;
         webTendons->get_Item(tendonIdx, &tendon);

         tendon->put_OutsideDiameter(pDuctData->pDuctLibEntry->GetOD());
         tendon->put_InsideDiameter(pDuctData->pDuctLibEntry->GetID());
         tendon->put_NominalDiameter(pDuctData->pDuctLibEntry->GetNominalDiameter());
         tendon->put_StrandCount(pDuctData->nStrands);
         tendon->putref_Material(tendonMaterial);

         tendon->put_JackingEnd((JackingEndType)pDuctData->JackingEnd);

   #pragma Reminder("UPDATE: need to model duct CG to strand CG offset")
         // need offset in X and Y direction as ducts can be 3D

         tendon->putref_SuperstructureMemberSegment(pSSMbrSegment);

         tendons->Add(tendon);
      }
   }

   tendons.CopyTo(ppTendons);

   return true;
}

bool CBridgeAgentImp::CreateTendons(const CBridgeDescription2* pBridgeDesc,const CGirderKey& girderKey,ISuperstructureMember* pSSMbr,ITendonCollection** ppTendons) const
{
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(girderKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   const CPTData* pPTData = pGirder->GetPostTensioning();
   DuctIndexType nDucts = pPTData->GetDuctCount();

   if (nDucts == 0)
   {
      return false; // nothing created
   }

   const auto* pStrand = pPTData->pStrand;

   GirderIDType gdrID = pGirder->GetID();

   const CTimelineManager* pTimelineMgr = pBridgeDesc->GetTimelineManager();

   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);
   for ( DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++ )
   {
      const CDuctData* pDuctData = pPTData->GetDuct(ductIdx);
      CComPtr<ITendonCollection> webTendons;

      switch (pDuctData->DuctGeometryType)
      {
      case CDuctGeometry::Parabolic:
         CreateParabolicTendon(girderKey,ductIdx,pSSMbr,pDuctData->ParabolicDuctGeometry,&webTendons);
         break;

      case CDuctGeometry::Linear:
         CreateLinearTendon(girderKey, ductIdx, pSSMbr,pDuctData->LinearDuctGeometry,&webTendons);
         break;

      case CDuctGeometry::Offset:
         CreateOffsetTendon(girderKey, ductIdx, pSSMbr,pDuctData->OffsetDuctGeometry,tendons,&webTendons);
         break;
      }

      // create tendon material
      std::vector<IntervalIndexType> vTendonStressingIntervals = m_IntervalManager.GetGirderTendonStressingIntervals(girderKey);
      std::map<IntervalIndexType,CComPtr<IPrestressingStrand>> tendonMaterials;
      for (const auto& stressTendonIntervalIdx : vTendonStressingIntervals)
      {
         CComPtr<IPrestressingStrand> tendonMaterial;
         tendonMaterial.CoCreateInstance(CLSID_PrestressingStrand);
         tendonMaterial->put_Name(CComBSTR(pStrand->GetName().c_str()));
         tendonMaterial->put_Grade((StrandGrade)pStrand->GetGrade());
         tendonMaterial->put_Type((StrandMaterialType)pStrand->GetType());
         tendonMaterial->put_Size((StrandSize)pStrand->GetSize());

         // the tendons aren't part of the cross section when then are installed because
         // they are not yet grouted. assume the tendons are grouted into the section
         // in the interval that follows the interval when they are installed
         // that is why there is a +1 
         tendonMaterial->put_InstallationStage(stressTendonIntervalIdx+1);

         tendonMaterials.emplace_hint(tendonMaterials.end(),stressTendonIntervalIdx, tendonMaterial);
      }

      DuctIndexType nTendons;
      webTendons->get_Count(&nTendons);
      ATLASSERT(nTendons != 0); // should equal number of webs
      for (DuctIndexType tendonIdx = 0; tendonIdx < nTendons; tendonIdx++)
      {
         IntervalIndexType stressTendonIntervalIdx = m_IntervalManager.GetStressGirderTendonInterval(girderKey,nTendons*ductIdx+tendonIdx);
         auto found = tendonMaterials.find(stressTendonIntervalIdx);
         ATLASSERT(found != tendonMaterials.end());

         CComPtr<IPrestressingStrand> tendonMaterial(found->second);

         CComPtr<ITendon> tendon;
         webTendons->get_Item(tendonIdx,&tendon);

         tendon->put_OutsideDiameter( pDuctData->pDuctLibEntry->GetOD() );
         tendon->put_InsideDiameter( pDuctData->pDuctLibEntry->GetID() );
         tendon->put_NominalDiameter(pDuctData->pDuctLibEntry->GetNominalDiameter());
         tendon->put_StrandCount(pDuctData->nStrands);
         tendon->putref_Material(tendonMaterial);

         tendon->put_JackingEnd( (JackingEndType)pDuctData->JackingEnd );

#pragma Reminder("UPDATE: need to model duct CG to strand CG offset")
         // need offset in X and Y direction as ducts can be 3D

         tendon->putref_SuperstructureMember(pSSMbr);

         tendons->Add(tendon);
      }
   } // next duct

   tendons.CopyTo(ppTendons);

   return true;
}

void CBridgeAgentImp::CreateParabolicTendon(const CSegmentKey& segmentKey, DuctIndexType ductIdx, ISuperstructureMemberSegment* pSSMbrSegment, const CSegmentDuctData* pDuctGeometry, ITendonCollection** ppTendons) const
{
   ATLASSERT(pDuctGeometry->DuctGeometryType == CSegmentDuctData::Parabolic);

   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   // since we are in the process of validating the bridge model, we have to
   // dig into the segment object to get the number of webs
   Float64 Xs = 0;
   CComPtr<IShape> shape;
   pSSMbrSegment->get_GirderShape(Xs, sbRight, cstGirder, &shape);

   CComQIPtr<IGirderSection> section(shape);
   WebIndexType nWebs;
   section->get_WebCount(&nWebs);

   Float64 Ls;
   pSSMbrSegment->get_Length(&Ls);

   for (WebIndexType webIdx = 0; webIdx < nWebs; webIdx++)
   {
      CComPtr<ITendon> tendon;
      tendon.CoCreateInstance(CLSID_Tendon);
      tendons->Add(tendon);

      // distance along segment 
      Float64 z1 = 0;
      Float64 z2 = Ls / 2;
      Float64 z3 = Ls;

      Float64 y1 = ConvertSegmentDuctOffsetToDuctElevation(segmentKey, nullptr, z1, pDuctGeometry->DuctPoint[CSegmentDuctData::Left].first, pDuctGeometry->DuctPoint[CSegmentDuctData::Left].second);
      Float64 y2 = ConvertSegmentDuctOffsetToDuctElevation(segmentKey, nullptr, z2, pDuctGeometry->DuctPoint[CSegmentDuctData::Middle].first, pDuctGeometry->DuctPoint[CSegmentDuctData::Middle].second);
      Float64 y3 = ConvertSegmentDuctOffsetToDuctElevation(segmentKey, nullptr, z3, pDuctGeometry->DuctPoint[CSegmentDuctData::Right].first, pDuctGeometry->DuctPoint[CSegmentDuctData::Right].second);

      // locate the tendon horizontally in the girder cross section
      CComPtr<IPlane3d> webPlane;
      section->get_WebPlane(webIdx, &webPlane);

      Float64 x1, x2, x3;
      webPlane->GetX(y1, z1, &x1);
      webPlane->GetX(y2, z2, &x2);
      webPlane->GetX(y3, z3, &x3);

      // create a tendon segment for left half of parabola
      CComPtr<IParabolicTendonSegment> parabolicTendonSegment;
      parabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

      CComPtr<IPoint3d> pntStart;
      CComPtr<IPoint3d> pntEnd;

      pntStart.CoCreateInstance(CLSID_Point3d);
      pntStart->Move(x1, y1, z1);

      pntEnd.CoCreateInstance(CLSID_Point3d);
      pntEnd->Move(x2, y2, z2);

      ATLASSERT(z1 < z2);
      parabolicTendonSegment->put_Start(pntStart);
      parabolicTendonSegment->put_End(pntEnd);
      parabolicTendonSegment->put_Slope(0.0);
      parabolicTendonSegment->put_SlopeEnd(qcbRight);
      tendon->AddSegment(parabolicTendonSegment);

      // create a tendon segment for right half of parabola
      parabolicTendonSegment.Release();
      parabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

      pntStart = pntEnd;
      pntEnd.Release();
      pntEnd.CoCreateInstance(CLSID_Point3d);
      pntEnd->Move(x3, y3, z3);

      ATLASSERT(z2 < z3);
      parabolicTendonSegment->put_Start(pntStart);
      parabolicTendonSegment->put_End(pntEnd);
      parabolicTendonSegment->put_Slope(0.0);
      parabolicTendonSegment->put_SlopeEnd(qcbLeft);
      tendon->AddSegment(parabolicTendonSegment);
   } // next web

   tendons.CopyTo(ppTendons);
}

void CBridgeAgentImp::CreateParabolicTendon(const CGirderKey& girderKey, DuctIndexType ductIdx, ISuperstructureMember* pSSMbr,const CParabolicDuctGeometry& ductGeometry,ITendonCollection** ppTendons) const
{
   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   PierIndexType startPierIdx, endPierIdx;
   ductGeometry.GetRange(&startPierIdx, &endPierIdx);
   SpanIndexType startSpanIdx = (SpanIndexType)startPierIdx;
   SpanIndexType endSpanIdx   = (SpanIndexType)(endPierIdx-1);

   SpanIndexType startGroupSpanIdx, endGroupSpanIdx;
   GetGirderGroupSpans(girderKey.groupIndex, &startGroupSpanIdx, &endGroupSpanIdx);

   // x = left/right position in the girder cross section
   // y = elevation in the girder cross section (0 is at the top of the girder, positive is up so expect all values to be negative)
   // z = distance along girder (in Girder Coordinates)

   SegmentIndexType nSegments;
   pSSMbr->get_SegmentCount(&nSegments);

   CComPtr<ISuperstructureMemberSegment> segment;
   pSSMbr->get_Segment(0,&segment);

   // since we are in the process of validating the bridge model, we have to
   // dig into the segment object to get the number of webs
   Float64 Xs = 0.0;
   CComPtr<IShape> shape;
   segment->get_GirderShape(Xs,sbRight,cstGirder,&shape);

   CComQIPtr<IGirderSection> section(shape);
   WebIndexType nWebs;
   section->get_WebCount(&nWebs);

   for ( WebIndexType webIdx = 0; webIdx < nWebs; webIdx++ )
   {
      Float64 Ls = 0;

      CComPtr<ITendon> tendon;
      tendon.CoCreateInstance(CLSID_Tendon);

      tendons->Add(tendon);

      Float64 x1 = 0;
      Float64 z1 = 0;

      // if the tendon begins in a span other than the first span in the group,
      // advance the z to the actual start of the tendon in girder coordinates
      for (SpanIndexType spanIdx = startGroupSpanIdx; spanIdx < startSpanIdx; spanIdx++)
      {
         Float64 L = GetSpanLength(spanIdx, girderKey.girderIndex); // advance by span length

         if (spanIdx == 0)
         {
	         // if this is the first span, span length is measured from CL Brg
            // we need to adjust for the end distance at the start of the girder
	         Float64 end_dist = GetSegmentStartEndDistance(CSegmentKey(girderKey.groupIndex, girderKey.girderIndex, 0));
	         L += end_dist;
         }

         Ls += L;
         z1 += L;
	  }

      if (startSpanIdx != startGroupSpanIdx && startPierIdx != 0)
      {
         // the tendon is starting relative to an interior pier. the tendon starts at the
         // face of the precast segment, not the CL Pier.
         // adjust the start location of the segment
         //
         // --------------------+       +--------------------------
         //                     |       |
         //                     |       |
         // --------------------+       +--------------------------
         //                         |<->|--- brg_offset - end_dist
         //                             |<-- tendon starts here
         //
         // Segment index will be INVALID_INDEX if the segment is continuous over the pier.... which which case, 
         // we don't make the end size adjustment

         CSegmentKey backSegmentKey, aheadSegmentKey;
         GetSegmentsAtPier(startPierIdx, girderKey.girderIndex, &backSegmentKey, &aheadSegmentKey);
         Float64 brg_offset = (backSegmentKey.segmentIndex == INVALID_INDEX ? 0 : GetSegmentStartBearingOffset(aheadSegmentKey));
         Float64 end_dist = (aheadSegmentKey.segmentIndex == INVALID_INDEX ? 0 : GetSegmentStartEndDistance(aheadSegmentKey));
         Ls += (brg_offset - end_dist);
         z1 += (brg_offset - end_dist);
      }

      //
      // Start point to first low point
      //

      // start point
      PierIndexType pierIdx;
      Float64 dist,offset;
      CDuctGeometry::OffsetType offsetType;
      ductGeometry.GetStartPoint(&pierIdx,&dist,&offset,&offsetType);

      if (dist < 0)
      {
         // fractional measure
         Float64 L = GetSpanLength(startSpanIdx, girderKey.girderIndex);

         // adjust for the end distance at the start of the girder
         if (startSpanIdx == 0)
         {
	         Float64 end_dist = GetSegmentStartEndDistance(CSegmentKey(girderKey.groupIndex, girderKey.girderIndex, 0));
	         L += end_dist;
         }

         if (startSpanIdx == endSpanIdx && endSpanIdx == endGroupSpanIdx)
         {
            // there is only one span for this tendon and the tendon ends at the end of the group
            // adjust for the end distance at the end of the girder
            Float64 end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex, girderKey.girderIndex, nSegments - 1));
            L += end_dist;
         }

         // get the start of the girder to low point distance
         dist *= -L;
      }

      z1 += dist;
      Float64 y1 = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,z1,offset,offsetType);

      // Low Point
      ductGeometry.GetLowPoint(startSpanIdx,&dist,&offset,&offsetType);

      // dist is measured from the left end of the girder
      if ( dist < 0 ) // fraction of the distance between start and high point at first interior pier
      {
         Float64 L = GetSpanLength(startSpanIdx,girderKey.girderIndex);

         // adjust for the end distance at the start of the girder
         if (startSpanIdx == 0)
         {
	         Float64 end_dist = GetSegmentStartEndDistance(CSegmentKey(girderKey.groupIndex, girderKey.girderIndex, 0));
	         L += end_dist;
         }

         if (startSpanIdx == endSpanIdx && endSpanIdx == endGroupSpanIdx)
         {
            // there is only one span for this tendon and the tendon ends at the end of the group
            // adjust for the end distance at the end of the girder
            Float64 end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex,girderKey.girderIndex,nSegments-1));
            L += end_dist;
         }

         // get the start of girder to low point distance
         dist *= -L;
      }

      Float64 x2 = x1; // dummy (x1 and x2 are computed from the web plane below)
      Float64 z2 = z1 + dist; // this is the location of the low point

      if (IsLE(z2, z1))
      {
         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         CString strMsg;
         strMsg.Format(_T("%s, Span %s, Duct %d: Start to Low segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(startSpanIdx), LABEL_DUCT(ductIdx));
         pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

         break; // get the heck outta here
      }

      ATLASSERT(z1 < z2);

      Float64 y2 = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,z2,offset,offsetType);

      // locate the tendon horizontally in the girder cross section
      CComPtr<IPlane3d> webPlane;
      section->get_WebPlane(webIdx,&webPlane);

      webPlane->GetX(y1,z1,&x1);
      webPlane->GetX(y2,z2,&x2);

      // create a tendon segment
      CComPtr<IParabolicTendonSegment> parabolicTendonSegment;
      parabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

      CComPtr<IPoint3d> pntStart;
      CComPtr<IPoint3d> pntEnd;

      pntStart.CoCreateInstance(CLSID_Point3d);
      pntStart->Move(x1,y1,z1);

      pntEnd.CoCreateInstance(CLSID_Point3d);
      pntEnd->Move(x2,y2,z2);

      parabolicTendonSegment->put_Start(pntStart);
      parabolicTendonSegment->put_End(pntEnd);
      parabolicTendonSegment->put_Slope(0.0);
      parabolicTendonSegment->put_SlopeEnd(qcbRight);
      tendon->AddSegment(parabolicTendonSegment);

      // x1,y1,z1 become coordinates at the low point
      x1 = x2;
      y1 = y2;
      z1 = z2;

      //
      // Low Point to High Point to Low Point
      //
      Float64 x3, y3, z3;
      for ( PierIndexType pierIdx = startPierIdx+1; pierIdx < endPierIdx; pierIdx++ )
      {
         SpanIndexType prevSpanIdx = SpanIndexType(pierIdx-1);
         SpanIndexType nextSpanIdx = prevSpanIdx+1;

         Float64 distLeftIP, highOffset, distRightIP;
         CDuctGeometry::OffsetType highOffsetType;
         ductGeometry.GetHighPoint(pierIdx,&distLeftIP,&highOffset,&highOffsetType,&distRightIP);

         // low to inflection point
         Float64 L = GetSpanLength(prevSpanIdx,girderKey.girderIndex);
         if ( prevSpanIdx == startSpanIdx )
         {
            // adjust for the end distance at the start of the girder
            Float64 end_dist = GetSegmentStartEndDistance(CSegmentKey(girderKey.groupIndex,girderKey.girderIndex,0));
            L += end_dist;
         }
         Ls += L;

         x3 = x2; // dummy
         z3 = Ls;
         y3 = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,z3,highOffset,highOffsetType);

         if ( distLeftIP < 0 ) // fraction of distance between low and high point
         {
            distLeftIP *= -(z3-z1);
         }

         z2 = z3 - distLeftIP; // inflection point measured from high point... want z2 measured from start of span

         if (IsLE(z2, z1))
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            CString strMsg;
            strMsg.Format(_T("%s, Span %s, Duct %d: Low to IP segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(prevSpanIdx), LABEL_DUCT(ductIdx));
            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

            break; // get the heck outta here
         }

         ATLASSERT(z1 < z2);

         // elevation at inflection point (slope at low and high points must be zero)
         Float64 y2 = (y3*(z2-z1) + y1*(z3-z2))/(z3-z1);

         webPlane->GetX(y2,z2,&x2);
         webPlane->GetX(y3,z3,&x3);

         CComPtr<IParabolicTendonSegment> leftParabolicTendonSegment;
         leftParabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

         CComPtr<IPoint3d> pntStart;
         pntStart.CoCreateInstance(CLSID_Point3d);
         pntStart->Move(x1,y1,z1);

         CComPtr<IPoint3d> pntInflection;
         pntInflection.CoCreateInstance(CLSID_Point3d);
         pntInflection->Move(x2,y2,z2);
         leftParabolicTendonSegment->put_Start(pntStart);
         leftParabolicTendonSegment->put_End(pntInflection);
         leftParabolicTendonSegment->put_Slope(0.0);
         leftParabolicTendonSegment->put_SlopeEnd(qcbLeft);
         tendon->AddSegment(leftParabolicTendonSegment);

         // inflection to high point
         CComPtr<IParabolicTendonSegment> rightParabolicTendonSegment;
         rightParabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

         CComPtr<IPoint3d> pntEnd;
         pntEnd.CoCreateInstance(CLSID_Point3d);
         pntEnd->Move(x3,y3,z3);


         if (IsLE(z3, z2))
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            CString strMsg;
            strMsg.Format(_T("%s, Span %s, Duct %d: IP to High segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(prevSpanIdx), LABEL_DUCT(ductIdx));
            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

            break; // get the heck outta here
         }
         ATLASSERT(z2 < z3);

         rightParabolicTendonSegment->put_Start(pntInflection);
         rightParabolicTendonSegment->put_End(pntEnd);
         rightParabolicTendonSegment->put_Slope(0.0);
         rightParabolicTendonSegment->put_SlopeEnd(qcbRight);
         tendon->AddSegment(rightParabolicTendonSegment);

         // high to inflection point
         ductGeometry.GetLowPoint(pierIdx,&dist,&offset,&offsetType);
         x1 = x3;
         z1 = z3; 
         y1 = y3;

         L = GetSpanLength(nextSpanIdx,girderKey.girderIndex);
         if ( nextSpanIdx == endSpanIdx )
         {
            // adjust for the end distance at the end of the girder
            Float64 end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex,girderKey.girderIndex,nSegments-1));
            L += end_dist;
         }

         if ( dist < 0 ) // fraction of span length
         {
            dist *= -L;
         }

         if ( nextSpanIdx == endSpanIdx )
         {
            // for the last span, low point is measured from right end... make it 
            // measured from the left end
            dist = L - dist;
         }

         z3 = z1 + dist; // low point, measured from previous high point
         y3 = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,z3,offset,offsetType);

         if ( distRightIP < 0 ) // fraction of distance between high and low point
         {
            distRightIP *= -(z3 - z1);
         }

         z2 = z1 + distRightIP; // inflection point measured from high point

         if (IsLE(z2, z1))
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            CString strMsg;
            strMsg.Format(_T("%s, Span %s, Duct %d: High to IP segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(nextSpanIdx), LABEL_DUCT(ductIdx));
            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

            break; // get the heck outta here
         }

         ATLASSERT(z1 < z2);

         y2 = (y3*(z2-z1) + y1*(z3-z2))/(z3-z1);

         webPlane->GetX(y2,z2,&x2);
         webPlane->GetX(y3,z3,&x3);

         leftParabolicTendonSegment.Release();
         leftParabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

         pntStart.Release();
         pntStart.CoCreateInstance(CLSID_Point3d);
         pntStart->Move(x1,y1,z1);

         pntInflection.Release();
         pntInflection.CoCreateInstance(CLSID_Point3d);
         pntInflection->Move(x2,y2,z2);

         leftParabolicTendonSegment->put_Start(pntStart);
         leftParabolicTendonSegment->put_End(pntInflection);
         leftParabolicTendonSegment->put_Slope(0.0);
         leftParabolicTendonSegment->put_SlopeEnd(qcbLeft);
         tendon->AddSegment(leftParabolicTendonSegment);

         // inflection point to low point

         if (IsLE(z3, z2))
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            CString strMsg;
            strMsg.Format(_T("%s, Span %s, Duct %d: IP to Low segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(nextSpanIdx), LABEL_DUCT(ductIdx));
            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

            break; // get the heck outta here
         }

         ATLASSERT(z2 < z3);

         rightParabolicTendonSegment.Release();
         rightParabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

         pntEnd.Release();
         pntEnd.CoCreateInstance(CLSID_Point3d);
         pntEnd->Move(x3,y3,z3);

         rightParabolicTendonSegment->put_Start(pntInflection);
         rightParabolicTendonSegment->put_End(pntEnd);
         rightParabolicTendonSegment->put_Slope(0.0);
         rightParabolicTendonSegment->put_SlopeEnd(qcbRight);
         tendon->AddSegment(rightParabolicTendonSegment);

         z1 = z3;
         y1 = y3;
         x1 = x3;
      }

      //
      // last low point to end
      //

      // distance is measured from the right end of the girder
      ductGeometry.GetEndPoint(&pierIdx,&dist,&offset,&offsetType);
      if ( dist < 0 ) // fraction of last span length
      {
         // get the cl-brg to cl-brg length for this girder in the end span
         Float64 L = GetSpanLength(endSpanIdx,girderKey.girderIndex);

         // adjust for the end distance at the end of the girder
         Float64 end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex,girderKey.girderIndex,nSegments-1));
         L += end_dist;

         if (startSpanIdx == endSpanIdx && endSpanIdx == endGroupSpanIdx)
         {
            // there is only one span for this tendon and the tendon ends at the end of the group
            // adjust for the end distance at the end of the girder
            end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex,girderKey.girderIndex,0));
            L += end_dist;
         }

         dist *= -L;
      }

      // work backwards from the right end of the girder to the previous low point
      Float64 Lg = GetGirderLength(girderKey); // End-to-end length of full girder

      if (endSpanIdx < endGroupSpanIdx)
      {
         // if the tendon ends before the end of the girder, adjust for the end distance at the right end of the girder
	      Float64 end_dist = GetSegmentEndEndDistance(CSegmentKey(girderKey.groupIndex, girderKey.girderIndex, nSegments - 1));
	      Lg -= end_dist;
      }

      // remove the span length of all the spans at the right end of the girder that are after the end of the tendon
      for (SpanIndexType spanIdx = endSpanIdx+1; spanIdx <= endGroupSpanIdx; spanIdx++)
      {
         Float64 L = GetSpanLength(spanIdx, girderKey.girderIndex);
         Lg -= L;
      }

      PierIndexType endGroupPierIdx = (PierIndexType)(endGroupSpanIdx - 1);
      if (endSpanIdx != endGroupSpanIdx && endPierIdx != endGroupPierIdx)
      {
         // the tendon is ending relative to an interior pier. the tendon ends at the
         // face of the precast segment, not the CL Pier.
         // adjust the end location of the segment
         //
         // --------------------+       +--------------------------
         //                     |       |
         //                     |       |
         // --------------------+       +--------------------------
         //                     |<->|--- brg_offset - end_dist
         //                     |<-- tendon ends here

         // Segment index will be INVALID_INDEX if the segment is continuous over the pier.... which which case, 
         // we don't make the end size adjustment

         CSegmentKey backSegmentKey, aheadSegmentKey;
         GetSegmentsAtPier(endPierIdx, girderKey.girderIndex, &backSegmentKey, &aheadSegmentKey);
         Float64 brg_offset = (backSegmentKey.segmentIndex == INVALID_INDEX ? 0 : GetSegmentEndBearingOffset(backSegmentKey));
         Float64 end_dist = (aheadSegmentKey.segmentIndex == INVALID_INDEX ? 0 : GetSegmentEndEndDistance(backSegmentKey));
         Lg -= (brg_offset - end_dist);
      }

      x2 = x1; // dummy
      z2 = Lg - dist; // dist is measured from the end of the bridge

      if (IsLE(z2, z1))
      {
         GET_IFACE(IEAFStatusCenter, pStatusCenter);
         CString strMsg;
         strMsg.Format(_T("%s, Span %s, Duct %d: Low to End segment is invalid. Correct duct definition."), LABEL_GIRDER(girderKey), LABEL_SPAN(endSpanIdx), LABEL_DUCT(ductIdx));
         pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionError, strMsg));

         break; // get the heck outta here
      }

      ATLASSERT(z1 < z2);

      y2 = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,z2,offset,offsetType);

      webPlane->GetX(y1,z1,&x1);
      webPlane->GetX(y2,z2,&x2);

      parabolicTendonSegment.Release();
      parabolicTendonSegment.CoCreateInstance(CLSID_ParabolicTendonSegment);

      pntStart.Release();
      pntStart.CoCreateInstance(CLSID_Point3d);
      pntStart->Move(x1,y1,z1);

      pntEnd.Release();
      pntEnd.CoCreateInstance(CLSID_Point3d);
      pntEnd->Move(x2,y2,z2);

      parabolicTendonSegment->put_Start(pntStart);
      parabolicTendonSegment->put_End(pntEnd);
      parabolicTendonSegment->put_Slope(0.0);
      parabolicTendonSegment->put_SlopeEnd(qcbLeft);
      tendon->AddSegment(parabolicTendonSegment);
   } // next web

   tendons.CopyTo(ppTendons);
}

void CBridgeAgentImp::CreateLinearTendon(const CSegmentKey& segmentKey, DuctIndexType ductIdx, ISuperstructureMemberSegment* pSSMbrSegment, const CSegmentDuctData* pDuctGeometry, ITendonCollection** ppTendons) const
{
   ATLASSERT(pDuctGeometry->DuctGeometryType == CSegmentDuctData::Linear);
   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   // since we are in the process of validating the bridge model, we have to
   // dig into the segment object to get the number of webs
   Float64 Xs = 0;
   CComPtr<IShape> shape;
   pSSMbrSegment->get_GirderShape(Xs, sbRight, cstGirder, &shape);

   CComQIPtr<IGirderSection> section(shape);
   WebIndexType nWebs;
   section->get_WebCount(&nWebs);

   Float64 Ls;
   pSSMbrSegment->get_Length(&Ls);

   for (WebIndexType webIdx = 0; webIdx < nWebs; webIdx++)
   {
      CComPtr<ITendon> tendon;
      tendon.CoCreateInstance(CLSID_Tendon);
      tendons->Add(tendon);

      // distance along segment 
      Float64 z1 = 0;
      Float64 z2 = Ls;

      Float64 y1 = ConvertSegmentDuctOffsetToDuctElevation(segmentKey, nullptr, z1, pDuctGeometry->DuctPoint[CSegmentDuctData::Left].first, pDuctGeometry->DuctPoint[CSegmentDuctData::Left].second);
      Float64 y2 = ConvertSegmentDuctOffsetToDuctElevation(segmentKey, nullptr, z2, pDuctGeometry->DuctPoint[CSegmentDuctData::Right].first, pDuctGeometry->DuctPoint[CSegmentDuctData::Right].second);

      // locate the tendon horizontally in the girder cross section
      CComPtr<IPlane3d> webPlane;
      section->get_WebPlane(webIdx, &webPlane);

      Float64 x1, x2;
      webPlane->GetX(y1, z1, &x1);
      webPlane->GetX(y2, z2, &x2);

      // create a tendon segment 
      CComPtr<IPoint3d> pntStart;
      CComPtr<IPoint3d> pntEnd;

      pntStart.CoCreateInstance(CLSID_Point3d);
      pntStart->Move(x1, y1, z1);

      pntEnd.CoCreateInstance(CLSID_Point3d);
      pntEnd->Move(x2, y2, z2);

      ATLASSERT(z1 < z2);
      CComPtr<ILinearTendonSegment> linearTendonSegment;
      linearTendonSegment.CoCreateInstance(CLSID_LinearTendonSegment);
      linearTendonSegment->put_Start(pntStart);
      linearTendonSegment->put_End(pntEnd);

      CComQIPtr<ITendonSegment> tendonSegment(linearTendonSegment);
      tendon->AddSegment(tendonSegment);
   } // next web

   tendons.CopyTo(ppTendons);
}

void CBridgeAgentImp::CreateLinearTendon(const CGirderKey& girderKey, DuctIndexType ductIdx, ISuperstructureMember* pSSMbr,const CLinearDuctGeometry& ductGeometry,ITendonCollection** ppTendons) const
{
   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   CComPtr<ISuperstructureMemberSegment> segment;
   pSSMbr->get_Segment(0,&segment);

   CComPtr<IShape> shape;
   segment->get_GirderShape(0,sbRight,cstGirder,&shape);

   Float64 Lg = GetGirderLength(girderKey);

   CComQIPtr<IGirderSection> section(shape);
   WebIndexType nWebs;
   section->get_WebCount(&nWebs);

   for ( WebIndexType webIdx = 0; webIdx < nWebs; webIdx++ )
   {
      CComPtr<ITendon> tendon;
      tendon.CoCreateInstance(CLSID_Tendon);

      tendons->Add(tendon);

      Float64 xStart = 0; // horizontal position in Girder Section Coordinates (distance from CL girder)
      Float64 zStart = 0; // distance along girder (Girder Coordinate System... same as Xg)
      Float64 offset;
      CDuctGeometry::OffsetType offsetType;
      ductGeometry.GetPoint(0,&zStart,&offset,&offsetType);

      if (zStart < 0 )
      {
         // fractional measure
         zStart *= -Lg;
      }

      // vertical position in Girder Section Coordinates (distance from top of girder)
      Float64 yStart = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,zStart,offset,offsetType);

      // get the location of the web plane in Girder Section Coordinates
      // this is the horizontal position of the web plane measured from the CL of girder
      CComPtr<IPlane3d> webPlane;
      section->get_WebPlane(webIdx,&webPlane);

      webPlane->GetX(yStart,zStart,&xStart);

      CLinearDuctGeometry::MeasurementType measurementType = ductGeometry.GetMeasurementType();

      CComPtr<ILinearTendonSegment> prevSegment;

      IndexType nPoints = ductGeometry.GetPointCount();
      ATLASSERT( 2 <= nPoints );
      for ( IndexType pointIdx = 1; pointIdx < nPoints; pointIdx++ )
      {
         Float64 location;
         ductGeometry.GetPoint(pointIdx,&location,&offset,&offsetType);

         // coordinates at end of girder
         Float64 xEnd = xStart; // assume web is constant distance away from CL Girder
         Float64 zEnd; // Xg at end. see below
         if ( measurementType == CLinearDuctGeometry::AlongGirder )
         {
            if ( location < 0 )
            {
               location *= -Lg;
            }

            zEnd = location;
         }
         else
         {
            // location is distance from previous point
            zEnd = zStart + location;
         }

         if (Lg < zEnd)
         {
            GET_IFACE(IEAFStatusCenter, pStatusCenter);
            CString strMsg;
            strMsg.Format(_T("%s, Duct %d: Point %d is beyond the end of the girder. This point has been ignored. Correct duct definition."),LABEL_GIRDER(girderKey),LABEL_DUCT(ductIdx),LABEL_INDEX(pointIdx));
            pStatusCenter->Add(std::make_shared<pgsGirderDescriptionStatusItem>(CSegmentKey(girderKey, ALL_SEGMENTS), GIRDERDLG_PAGE_GENERAL, m_StatusGroupID, m_scidGirderDescriptionWarning, strMsg));
            continue; // skip to next point
         }

         Float64 yEnd = ConvertDuctOffsetToDuctElevation(girderKey,nullptr,zEnd,offset,offsetType);

         CComPtr<IPoint3d> pntStart;
         pntStart.CoCreateInstance(CLSID_Point3d);
         pntStart->Move(xStart,yStart,zStart);

         CComPtr<IPoint3d> pntEnd;
         pntEnd.CoCreateInstance(CLSID_Point3d);
         pntEnd->Move(xEnd,yEnd,zEnd);

         CComPtr<ILinearTendonSegment> linearTendonSegment;
         linearTendonSegment.CoCreateInstance(CLSID_LinearTendonSegment);
         linearTendonSegment->put_Start(pntStart);
         linearTendonSegment->put_End(pntEnd);

         CComQIPtr<ITendonSegment> tendonSegment(linearTendonSegment);
         tendon->AddSegment(tendonSegment);

         linearTendonSegment->putref_PrevTendonSegment(prevSegment);
         if ( prevSegment )
         {
            prevSegment->putref_NextTendonSegment(tendonSegment);
         }

         // start of next segment is end of this segment
         xStart = xEnd;
         yStart = yEnd;
         zStart = zEnd;

         prevSegment = tendonSegment;
      }
   }

   tendons.CopyTo(ppTendons);
}

void CBridgeAgentImp::CreateOffsetTendon(const CGirderKey& girderKey, DuctIndexType ductIdx, ISuperstructureMember* pSSMbr,const COffsetDuctGeometry& ductGeometry,ITendonCollection* refTendons,ITendonCollection** ppTendons) const
{
   ATLASSERT(false); // this option isn't fully supported so it should be called.
   CComPtr<ITendonCollection> tendons;
   tendons.CoCreateInstance(CLSID_TendonCollection);

   GET_IFACE(IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData*    pGroup      = pBridgeDesc->GetGirderGroup(girderKey.groupIndex);
   const CSplicedGirderData*  pGirder     = pGroup->GetGirder(girderKey.girderIndex);
   const CPTData*             pPTData     = pGirder->GetPostTensioning();

   CComPtr<ISuperstructureMemberSegment> segment;
   pSSMbr->get_Segment(0,&segment);

   CComPtr<IShape> shape;
   segment->get_GirderShape(0,sbRight,cstGirder,&shape);

   CComQIPtr<IGirderSection> section(shape);
   WebIndexType nWebs;
   section->get_WebCount(&nWebs);

   for ( WebIndexType webIdx = 0; webIdx < nWebs; webIdx++ )
   {
      CComPtr<IOffsetTendon> offsetTendon;
      offsetTendon.CoCreateInstance(CLSID_OffsetTendon);

      CComPtr<IPlane3d> webPlane;
      section->get_WebPlane(webIdx,&webPlane);

      tendons->Add(offsetTendon);

      CComPtr<ITendon> refTendon;
      refTendons->get_Item(ductGeometry.RefDuctIdx+webIdx,&refTendon);
      offsetTendon->putref_RefTendon(refTendon);

      Float64 z = 0;
      std::vector<COffsetDuctGeometry::Point>::const_iterator iter( ductGeometry.Points.begin() );
      std::vector<COffsetDuctGeometry::Point>::const_iterator iterEnd( ductGeometry.Points.end() );
      for ( ; iter != iterEnd; iter++ )
      {
         const COffsetDuctGeometry::Point& point = *iter;
         z += point.distance;

         CComPtr<IPoint3d> refPoint;
         refTendon->get_CG(z,tmPath,&refPoint);

         Float64 x;
         Float64 y;
         refPoint->get_X(&x);
         refPoint->get_Y(&y);
         y += point.offset;

         Float64 x_offset;
         webPlane->GetX(y,z,&x_offset);
         offsetTendon->AddOffset(z,x_offset-x,point.offset);
      }
   }

   tendons.CopyTo(ppTendons);
}

void CBridgeAgentImp::CreateOverlayDeckEdgePaths(const CBridgeDescription2* pBridgeDesc,IPath** ppLeftPath,IPath** ppRightPath)
{
   CComPtr<IPath> left_path, right_path;
   left_path.CoCreateInstance(CLSID_Path);
   right_path.CoCreateInstance(CLSID_Path);

   // Build  path along exterior girders
   GroupIndexType nGroups = pBridgeDesc->GetGirderGroupCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      GirderIndexType nGirders = pBridgeDesc->GetGirderGroup(grpIdx)->GetGirderCount();
      SegmentIndexType nSegments = pBridgeDesc->GetGirderGroup(grpIdx)->GetGirder(0)->GetSegmentCount();
      for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
      {
         CComPtr<IPoint2d> point_on_edge1;
         CComPtr<IPoint2d> point_on_edge2;
         CComPtr<IPoint2d> point_on_edge3;
         CComPtr<IPoint2d> point_on_edge4;

         // left edge - start of segment
         NoDeckEdgePoint(grpIdx,segIdx,pgsTypes::metStart,qcbLeft,&point_on_edge1);

         // left edge - end of segment
         NoDeckEdgePoint(grpIdx,segIdx,pgsTypes::metEnd,qcbLeft,&point_on_edge2);

         // right edge - start of segment
         NoDeckEdgePoint(grpIdx,segIdx,pgsTypes::metStart,qcbRight,&point_on_edge3);

         // right edge - end of segment
         NoDeckEdgePoint(grpIdx,segIdx,pgsTypes::metEnd,qcbRight,&point_on_edge4);

         CComPtr<IPathSegment> left_segment, right_segment;
         left_segment.CoCreateInstance(CLSID_PathSegment);
         right_segment.CoCreateInstance(CLSID_PathSegment);

         left_segment->ThroughPoints(point_on_edge1, point_on_edge2);
         right_segment->ThroughPoints(point_on_edge3, point_on_edge4);

         CComQIPtr<IPathElement> left_element(left_segment);
         CComQIPtr<IPathElement> right_element(right_segment);

         left_path->Add(left_element);
         right_path->Add(right_element);
      } // next segment
   } // next group

   left_path.CopyTo(ppLeftPath);
   right_path.CopyTo(ppRightPath);
}

WBFL::LRFD::REBARDEVLENGTHDETAILS CBridgeAgentImp::GetRebarDevelopmentLengthDetails(const CSegmentKey& segmentKey, IRebar* rebar,pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, Float64 distFromBottom, bool bEpoxyCoated, bool bMeetsCoverRequirements) const
{
   USES_CONVERSION;
   CComBSTR name;
   rebar->get_Name(&name);

   WBFL::Materials::Rebar::Size size = WBFL::LRFD::RebarPool::GetBarSize(OLE2CT(name));

   Float64 Ab, db, fy;
   rebar->get_NominalArea(&Ab);
   rebar->get_NominalDiameter(&db);
   rebar->get_YieldStrength(&fy);
   return GetRebarDevelopmentLengthDetails(segmentKey, size, Ab, db, fy, type, fc, isFct, Fct, distFromBottom, bEpoxyCoated, bMeetsCoverRequirements);
}

void ComputeBarrierShapeToeLocations(IShape* pShape, Float64* leftToe, Float64* rightToe)
{
   // barrier toe is at X=0.0 of shape. Clip a very shallow rect at this elevation and use the width
   // of the clipped shape as the toe bounds.
   CComPtr<IRect2d> rect;
   rect.CoCreateInstance(CLSID_Rect2d);
   rect->SetBounds(-1.0e06, 1.0e06, 0.0, 1.0e-04);

   CComPtr<IShape> clip_shape;
   pShape->ClipIn(rect, &clip_shape);
   if (clip_shape)
   {
      CComPtr<IRect2d> bbox;
      clip_shape->get_BoundingBox(&bbox);
      bbox->get_Left(leftToe);
      bbox->get_Right(rightToe);
   }
   else
   {
      *leftToe = 0.0;
      *rightToe = 0.0;
   }
}

//////////////////////////////////////////////////////////////////////
// Strands, girder orientation and piers

void CBridgeAgentImp::ValidateSegmentOrientation(const CSegmentKey& segmentKey) const
{
   VALIDATE(GIRDER);

   // Orientation was cached by geometry model builder
   Float64 orientation = 0.0;
   auto found = m_GirderOrientationCollection.find(segmentKey);
   if (found != m_GirderOrientationCollection.end())
   {
      orientation = found->second.m_Orientation;
   }
   else
   {
      ATLASSERT(0); // should never happen
   }

   // Store orientation in model
   CComPtr<ISuperstructureMember> ssmbr;
   GetSuperstructureMember(segmentKey,&ssmbr);

   CComPtr<ISuperstructureMemberSegment> segment;
   ssmbr->get_Segment(segmentKey.segmentIndex,&segment);

   segment->put_Orientation(orientation);
}

void CBridgeAgentImp::CreateStrandModel(IPrecastGirder* girder,ISuperstructureMemberSegment* segment,const CPrecastSegmentData* pSegment, const GirderLibraryEntry* pGirderEntry) const
{
   // this is a factory method that creates and configures prestressing strand models for the generic bridge model
   const auto& segmentKey(pSegment->GetSegmentKey());

   Float64 Lg;
   girder->get_GirderLength(&Lg);

   if (pSegment->Strands.GetStrandDefinitionType() == pgsTypes::sdtDirectStrandInput)
   {
      // direct strand input defines each strand individually,
      // for this we use a strand point model
      CComPtr<IStrandPointModel> strandPointModel;
      strandPointModel.CoCreateInstance(CLSID_StrandPointModel);

      girder->putref_StrandModel(strandPointModel);

      // layout the harping points
      std::array<Float64, 4> Xhp;
      ResolveHarpPointLocations(pSegment, nullptr, Xhp);

      strandPointModel->put_EndHarpingPointReference(hprEndOfGirder);
      strandPointModel->put_EndHarpingPointMeasure(hpmAbsoluteDistance);
      strandPointModel->SetEndHarpingPoints(Xhp[ZoneBreakType::Start], Lg - Xhp[ZoneBreakType::End]);

      strandPointModel->put_HarpingPointReference(hprEndOfGirder);
      strandPointModel->put_HarpingPointMeasure(hpmAbsoluteDistance);
      strandPointModel->SetHarpingPoints(Xhp[ZoneBreakType::LeftBreak], Lg - Xhp[ZoneBreakType::RightBreak]);

      // harping points are explicitly defined so there isn't a minimum
      strandPointModel->put_UseMinHarpPointDistance(VARIANT_FALSE);
      strandPointModel->put_MinHarpPointDistance(0.0);
   }
   else
   {
      // all other strand input methods use a grid-based model with the assumption of 
      // strand symmetry about a vertical axis (center of girder or center of web(eg asymmetric deck bulb tee girders))
      CComPtr<IStrandGridModel> strandGridModel;
      strandGridModel.CoCreateInstance(CLSID_StrandGridModel);

      girder->putref_StrandModel(strandGridModel);

      // layout the harping points (assuming this is not a sdtDirectRowInput...
      // ... sdtDirectRowInput harp point information modifies these settings below)
      strandGridModel->put_AllowOddNumberOfHarpedStrands(pGirderEntry->OddNumberOfHarpedStrands() ? VARIANT_TRUE : VARIANT_FALSE);
      strandGridModel->put_UseDifferentHarpedGridsAtEnds(pGirderEntry->IsDifferentHarpedGridAtEndsUsed() ? VARIANT_TRUE : VARIANT_FALSE);

      strandGridModel->put_UseMinHarpPointDistance(pGirderEntry->IsMinHarpingPointLocationUsed() ? VARIANT_TRUE : VARIANT_FALSE);
      strandGridModel->put_MinHarpPointDistance(pGirderEntry->GetMinHarpingPointLocation());

      GirderLibraryEntry::MeasurementLocation hpref = pGirderEntry->GetHarpingPointReference();
      GirderLibraryEntry::MeasurementType hpmeasure = pGirderEntry->GetHarpingPointMeasure();
      Float64 hpLoc = pGirderEntry->GetHarpingPointLocation();

      strandGridModel->put_HarpingPointReference(HarpPointReference(hpref));
      strandGridModel->put_HarpingPointMeasure(HarpPointMeasure(hpmeasure));
      strandGridModel->SetHarpingPoints(hpLoc, hpLoc);

      // For this strand definition type, the end harp points are always located at the end faces of the girder
      strandGridModel->put_EndHarpingPointReference(hprEndOfGirder);
      strandGridModel->put_EndHarpingPointMeasure(hpmFractionOfGirderLength);
      strandGridModel->SetEndHarpingPoints(0.0, 0.0);

      // Get height of girder section... going to needed this for
      // creating strand movers and filling up strand patterns...
      // since we are in an initialization/validation phase, we cannot
      // get the height from the IShapeProperties interface
      Float64 XsStart = 0.0;
      Float64 XsEnd;
      segment->get_Length(&XsEnd);

      Float64 XsHp1Loc, XsHp2Loc;
      strandGridModel->GetHarpingPointLocations(&XsHp1Loc, &XsHp2Loc);

      CComPtr<IShape> startShape, hp1Shape, hp2Shape, endShape;
      segment->get_GirderShape(XsStart, sbRight, cstGirder, &startShape);
      segment->get_GirderShape(XsHp1Loc, sbLeft, cstGirder, &hp1Shape);
      segment->get_GirderShape(XsHp2Loc, sbLeft, cstGirder, &hp2Shape);
      segment->get_GirderShape(XsEnd, sbLeft, cstGirder, &endShape);

      // bounding boxes of the section (height of section is height of bounding box)
      CComPtr<IRect2d> bbStart, bbHP1, bbHP2, bbEnd;
      startShape->get_BoundingBox(&bbStart);
      hp1Shape->get_BoundingBox(&bbHP1);
      hp2Shape->get_BoundingBox(&bbHP2);
      endShape->get_BoundingBox(&bbEnd);

      Float64 HgStart, HgHP1, HgHP2, HgEnd;
      bbStart->get_Height(&HgStart);
      bbHP1->get_Height(&HgHP1);
      bbHP2->get_Height(&HgHP2);
      bbEnd->get_Height(&HgEnd);


      // Create the strand movers
      // one at each location harped strand can be moved/adjusted based on the height
      // of the segment at those locations
      pgsTypes::AdjustableStrandType adjType = pSegment->Strands.GetAdjustableStrandType();

      CComPtr<IStrandMover> startStrandMover, hp1StrandMover, hp2StrandMover, endStrandMover;
      CreateStrandMover(pGirderEntry->GetName().c_str(), HgStart, adjType, &startStrandMover);
      CreateStrandMover(pGirderEntry->GetName().c_str(), HgHP1, adjType, &hp1StrandMover);
      CreateStrandMover(pGirderEntry->GetName().c_str(), HgHP2, adjType, &hp2StrandMover);
      CreateStrandMover(pGirderEntry->GetName().c_str(), HgEnd, adjType, &endStrandMover);
      ATLASSERT(startStrandMover != nullptr);
      ATLASSERT(hp1StrandMover != nullptr);
      ATLASSERT(hp2StrandMover != nullptr);
      ATLASSERT(endStrandMover != nullptr);

      strandGridModel->SetStrandMovers(startStrandMover, hp1StrandMover, hp2StrandMover, endStrandMover);

      // Fill up strand patterns
      std::array<CComPtr<IStrandGrid>,2> strGrd, harpGrdEnd, harpGrdHP, tempGrd;
      strandGridModel->get_StraightStrandGrid(etStart, &strGrd[etStart]);
      strandGridModel->get_HarpedStrandGridEnd(etStart, &harpGrdEnd[etStart]);
      strandGridModel->get_HarpedStrandGridHP(etStart, &harpGrdHP[etStart]);
      strandGridModel->get_TemporaryStrandGrid(etStart, &tempGrd[etStart]);

      strandGridModel->get_StraightStrandGrid(etEnd, &strGrd[etEnd]);
      strandGridModel->get_HarpedStrandGridEnd(etEnd, &harpGrdEnd[etEnd]);
      strandGridModel->get_HarpedStrandGridHP(etEnd, &harpGrdHP[etEnd]);
      strandGridModel->get_TemporaryStrandGrid(etEnd, &tempGrd[etEnd]);

      if (pSegment->Strands.GetStrandDefinitionType() == pgsTypes::sdtDirectRowInput)
      {
         // Not using the strand grid in the library... create the strand grid based on user input
         std::array<Float64, 4> Z;
         ResolveHarpPointLocations(pSegment, nullptr, Z);

         const auto strandRows = pSegment->Strands.GetStrandRows();
         for( const auto& strandRow : strandRows)
         {
            GridIndexType nGridPoints = strandRow.m_nStrands / 2; // strand grid is only half the full grid (just the grid on the positive X side)
            Float64 Xi = strandRow.m_Z / 2; // distance from CL Girder to first strand
            ATLASSERT(IsOdd(strandRow.m_nStrands) ? IsZero(Xi) : !IsZero(Xi));
            if (IsOdd(strandRow.m_nStrands))
            {
               nGridPoints++;
            }

            std::array<Float64,4> Y;
            ResolveStrandRowElevations(segmentKey, strandRow, Z, Y);

            for (GridIndexType gridPointIdx = 0; gridPointIdx < nGridPoints; gridPointIdx++)
            {
               Float64 X = Xi + gridPointIdx*strandRow.m_Spacing;

               CComPtr<IPoint2d> pntStart;
               pntStart.CoCreateInstance(CLSID_Point2d);
               pntStart->Move(X, Y[ZoneBreakType::Start]);

               CComPtr<IPoint2d> pntLeftHP;
               pntLeftHP.CoCreateInstance(CLSID_Point2d);
               pntLeftHP->Move(X, Y[ZoneBreakType::LeftBreak]);

               CComPtr<IPoint2d> pntRightHP;
               pntRightHP.CoCreateInstance(CLSID_Point2d);
               pntRightHP->Move(X, Y[ZoneBreakType::RightBreak]);

               CComPtr<IPoint2d> pntEnd;
               pntEnd.CoCreateInstance(CLSID_Point2d);
               pntEnd->Move(X, Y[ZoneBreakType::End]);

               switch (strandRow.m_StrandType)
               {
               case pgsTypes::Straight:
                  strGrd[etStart]->AddGridPoint(pntStart);
                  strGrd[etEnd]->AddGridPoint(pntEnd);
                  break;

               case pgsTypes::Harped:
                  strandGridModel->SetEndHarpingPoints(Z[ZoneBreakType::Start], Lg - Z[ZoneBreakType::End]);
                  strandGridModel->SetHarpingPoints(Z[ZoneBreakType::LeftBreak], Lg - Z[ZoneBreakType::RightBreak]);
                  strandGridModel->put_HarpingPointMeasure(hpmAbsoluteDistance);
                  strandGridModel->put_HarpingPointReference(hprEndOfGirder);
                  strandGridModel->put_EndHarpingPointMeasure(hpmAbsoluteDistance);
                  strandGridModel->put_EndHarpingPointReference(hprEndOfGirder);
                  strandGridModel->put_AllowOddNumberOfHarpedStrands(VARIANT_FALSE);

                  harpGrdEnd[etStart]->AddGridPoint(pntStart);
                  harpGrdEnd[etEnd]->AddGridPoint(pntEnd);

                  harpGrdHP[etStart]->AddGridPoint(pntLeftHP);
                  harpGrdHP[etEnd]->AddGridPoint(pntRightHP);

                  break;

               case pgsTypes::Temporary:
                  tempGrd[etStart]->AddGridPoint(pntStart);
                  tempGrd[etEnd]->AddGridPoint(pntEnd);
                  break;

               default:
                  ATLASSERT(false); // should never get here
               }
            }
         }
      }
      else
      {
         // not user defined
         pGirderEntry->ConfigureStraightStrandGrid(HgStart, HgEnd, strGrd[etStart], strGrd[etEnd]);
         pGirderEntry->ConfigureHarpedStrandGrids(HgStart, HgHP1, HgHP2, HgEnd, harpGrdEnd[etStart], harpGrdHP[etStart], harpGrdHP[etEnd], harpGrdEnd[etEnd]);
         pGirderEntry->ConfigureTemporaryStrandGrid(HgStart, HgEnd, tempGrd[etStart], tempGrd[etEnd]);
      }
   }

   // Create strand material
   CComPtr<IStrandModel> strandModel;
   girder->get_StrandModel(&strandModel);

   IntervalIndexType stressStrandIntervalIdx = m_IntervalManager.GetStressStrandInterval(segmentKey);

   const auto* pStrand = pSegment->Strands.GetStrandMaterial(pgsTypes::Straight);
   CComPtr<IPrestressingStrand> straightStrandMaterial;
   straightStrandMaterial.CoCreateInstance(CLSID_PrestressingStrand);
   straightStrandMaterial->put_Name(CComBSTR(pStrand->GetName().c_str()));
   straightStrandMaterial->put_Grade((StrandGrade)pStrand->GetGrade());
   straightStrandMaterial->put_Type((StrandMaterialType)pStrand->GetType());
   straightStrandMaterial->put_Size((StrandSize)pStrand->GetSize());
   straightStrandMaterial->put_InstallationStage(stressStrandIntervalIdx);
   strandModel->putref_StrandMaterial(Straight, straightStrandMaterial);

   pStrand = pSegment->Strands.GetStrandMaterial(pgsTypes::Harped);
   CComPtr<IPrestressingStrand> harpedStrandMaterial;
   harpedStrandMaterial.CoCreateInstance(CLSID_PrestressingStrand);
   harpedStrandMaterial->put_Name(CComBSTR(pStrand->GetName().c_str()));
   harpedStrandMaterial->put_Grade((StrandGrade)pStrand->GetGrade());
   harpedStrandMaterial->put_Type((StrandMaterialType)pStrand->GetType());
   harpedStrandMaterial->put_Size((StrandSize)pStrand->GetSize());
   harpedStrandMaterial->put_InstallationStage(stressStrandIntervalIdx);
   strandModel->putref_StrandMaterial(Harped, harpedStrandMaterial);

   stressStrandIntervalIdx = GetTemporaryStrandStressingInterval(segmentKey);
   auto tsRemovalIntervalIdx = m_IntervalManager.GetTemporaryStrandRemovalInterval(segmentKey);
   pStrand = pSegment->Strands.GetStrandMaterial(pgsTypes::Temporary);
   CComPtr<IPrestressingStrand> temporaryStrandMaterial;
   temporaryStrandMaterial.CoCreateInstance(CLSID_PrestressingStrand);
   temporaryStrandMaterial->put_Name(CComBSTR(pStrand->GetName().c_str()));
   temporaryStrandMaterial->put_Grade((StrandGrade)pStrand->GetGrade());
   temporaryStrandMaterial->put_Type((StrandMaterialType)pStrand->GetType());
   temporaryStrandMaterial->put_Size((StrandSize)pStrand->GetSize());
   temporaryStrandMaterial->put_InstallationStage(stressStrandIntervalIdx);
   temporaryStrandMaterial->put_RemovalStage(tsRemovalIntervalIdx);
   strandModel->putref_StrandMaterial(Temporary, temporaryStrandMaterial);
}

HRESULT CBridgeAgentImp::CreateSection(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,pgsTypes::SectionPropertyType sectPropType,pgsTypes::SectionCoordinateType coordinateType,IndexType* pGdrIdx,IndexType* pSlabIdx,ISection** ppSection) const
{
   VALIDATE(BRIDGE);

   pgsTypes::HaunchAnalysisSectionPropertiesType haunchAnalysisType = GetHaunchAnalysisSectionPropertiesType();

   const CSegmentKey& segmentKey = poi.GetSegmentKey();

   IntervalIndexType lastNoncompositeIntervalIdx = GetLastNoncompositeInterval();
   bool bFollowMatingSurface = (intervalIdx <= lastNoncompositeIntervalIdx ? false : IsAsymmetricGirder(segmentKey));

   Float64 Xs = poi.GetDistFromStart();
   GirderIDType gdrID = GetSuperstructureMemberID(segmentKey);

   SectionBias sectionBias = GetSectionBias(poi);
   if ( sectPropType == pgsTypes::sptGrossNoncomposite       ||
        sectPropType == pgsTypes::sptGross                   || 
        sectPropType == pgsTypes::sptTransformedNoncomposite || 
        sectPropType == pgsTypes::sptTransformed             || 
        sectPropType == pgsTypes::sptNetGirder )
   {
      // use tool to create section
      CComPtr<ISection> section;
      HRESULT hr = m_SectCutTool->CreateGirderSectionBySegment(m_Bridge,gdrID,segmentKey.segmentIndex,Xs,sectionBias,(SectionCoordinateSystemType)coordinateType,intervalIdx,(SectionPropertyMethod)sectPropType,(HaunchDepthMethod)haunchAnalysisType, bFollowMatingSurface && IsZero(GetOrientation(segmentKey)),pGdrIdx,pSlabIdx,&section);
      ATLASSERT(SUCCEEDED(hr));

      return section.CopyTo(ppSection);
   }
   else if ( sectPropType == pgsTypes::sptNetDeck )
   {
      CComPtr<ISection> deckSection;
      HRESULT hr = m_SectCutTool->CreateNetDeckSection(m_Bridge,gdrID,segmentKey.segmentIndex,Xs, sectionBias, (SectionCoordinateSystemType)coordinateType,intervalIdx,(HaunchDepthMethod)haunchAnalysisType, bFollowMatingSurface, &deckSection);
      ATLASSERT(SUCCEEDED(hr));

      *pGdrIdx = INVALID_INDEX;
      *pSlabIdx = 0;

      return deckSection.CopyTo(ppSection);
   }

   ATLASSERT(false); // should never get here
   return E_FAIL;
}

Float64 CBridgeAgentImp::ComputeYtopGirder(IShapeProperties* compositeProps,IShape* pShape) const
{
   Float64 Ybc;
   compositeProps->get_Ybottom(&Ybc);

   Float64 Hg;
   CComQIPtr<IGirderSection> gdrSection(pShape);
   if (gdrSection)
   {
      gdrSection->get_NominalHeight(&Hg);
   }
   else
   { 
      CComPtr<IShapeProperties> shapeProps;
      pShape->get_ShapeProperties(&shapeProps);
      Float64 Yb, Yt;
      shapeProps->get_Ytop(&Yt);
      shapeProps->get_Ybottom(&Yb);
      Hg = Yt + Yb;
   }
   Float64 YtopGirder = Hg - Ybc;
   return YtopGirder;
}

PierIndexType CBridgeAgentImp::GetGenericBridgePierIndex(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const
{
   // Returns the index of a pier object in the generic bridge model
   // The pier index can be for a regular pier or a temporary support
   // ONLY USE THIS PIER INDEX FOR ACCESSING PIER OBJECTS IN THE GENERIC BRIDGE MODEL (m_Bridge)
   CComPtr<IGirderLine> girderLine;
   GetGirderLine(segmentKey,&girderLine);

   CComPtr<IPierLine> pierLine;
   if ( endType == pgsTypes::metStart )
   {
      girderLine->get_StartPier(&pierLine);
   }
   else
   {
      girderLine->get_EndPier(&pierLine);
   }

   PierIndexType pierIdx;
   pierLine->get_Index(&pierIdx);
   return pierIdx;
}

void CBridgeAgentImp::GetGenericBridgePier(PierIndexType pierIdx,IBridgePier** ppPier) const
{
   // pierIdx is a permanent pier index
   VALIDATE(BRIDGE);
   PierIDType pierID = ::GetPierLineID(pierIdx); // generic bridge pier ID

   CComPtr<IPierCollection> piers;
   m_Bridge->get_Piers(&piers);

   CComPtr<IBridgeGeometry> bridgeGeometry;
   m_Bridge->get_BridgeGeometry(&bridgeGeometry);
   IndexType nPierLines;
   bridgeGeometry->get_PierLineCount(&nPierLines);
   for (IndexType pierLineIdx = 0; pierLineIdx < nPierLines; pierLineIdx++ )
   {
      CComPtr<IPierLine> pierLine;
      bridgeGeometry->GetPierLine(pierLineIdx,&pierLine);
      PierIDType pierLineID;
      pierLine->get_ID(&pierLineID);

      if ( pierID == pierLineID )
      {
         piers->get_Item(pierLineIdx,ppPier);
         return;
      }
   }

   ATLASSERT(false); // should never get here
}

CContinuousStrandFiller* CBridgeAgentImp::GetContinuousStrandFiller(const CSegmentKey& segmentKey) const
{
   StrandFillerCollection::iterator its = m_StrandFillers.find(segmentKey);
   if (its != m_StrandFillers.end())
   {
      CStrandFiller& pcfill = its->second;
      CContinuousStrandFiller* pfiller = dynamic_cast<CContinuousStrandFiller*>(&(pcfill));
      return pfiller;
   }
   else
   {
      ATLASSERT(false); // This will go badly. Filler should have been created already
      return nullptr;
   }
}

CDirectStrandFiller* CBridgeAgentImp::GetDirectStrandFiller(const CSegmentKey& segmentKey) const
{
   StrandFillerCollection::iterator its = m_StrandFillers.find(segmentKey);
   if (its != m_StrandFillers.end())
   {
      CStrandFiller& pcfill = its->second;
      CDirectStrandFiller* pfiller = dynamic_cast<CDirectStrandFiller*>(&(pcfill));
      return pfiller;
   }
   else
   {
      ATLASSERT(false); // This will go badly. Filler should have been created already
      return nullptr;
   }
}

void CBridgeAgentImp::InitializeStrandFiller(const GirderLibraryEntry* pGirderEntry, const CSegmentKey& segmentKey) const
{
   StrandFillerCollection::iterator its = m_StrandFillers.find(segmentKey);
   if (its != m_StrandFillers.end())
   {
      its->second.Init(pGirderEntry);
   }
   else
   {
      CStrandFiller filler;
      filler.Init(pGirderEntry);
      std::pair<StrandFillerCollection::iterator, bool>  sit = m_StrandFillers.insert(std::make_pair(segmentKey,filler));
      ATLASSERT(sit.second);
   }
}

void CBridgeAgentImp::CreateStrandMover(LPCTSTR strGirderName,Float64 Hg,pgsTypes::AdjustableStrandType adjType,IStrandMover** ppStrandMover) const
{
   GET_IFACE(ILibrary,pLib);
   const GirderLibraryEntry* pGirderEntry = pLib->GetGirderEntry(strGirderName);

   // get adjustable strand adjustment limits
   pgsTypes::FaceType endTopFace, endBottomFace;
   Float64 endTopLimit, endBottomLimit;
   PGS::Beams::BeamFactory::BeamFace etf, ebf;
   PGS::Beams::BeamFactory::BeamFace htf, hbf;
   pgsTypes::FaceType hpTopFace, hpBottomFace;
   Float64 hpTopLimit, hpBottomLimit;
   Float64 end_increment, hp_increment;

   if (adjType == pgsTypes::asHarped)
   {
      pGirderEntry->GetEndAdjustmentLimits(&endTopFace, &endTopLimit, &endBottomFace, &endBottomLimit);

      etf = endTopFace    == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;
      ebf = endBottomFace == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;

      pGirderEntry->GetHPAdjustmentLimits(&hpTopFace, &hpTopLimit, &hpBottomFace, &hpBottomLimit);

      htf = hpTopFace    == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;
      hbf = hpBottomFace == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;

      // only allow end adjustents if increment is non-negative
      end_increment = pGirderEntry->IsVerticalAdjustmentAllowedEnd() ?  pGirderEntry->GetEndStrandIncrement() : -1.0;
      hp_increment  = pGirderEntry->IsVerticalAdjustmentAllowedHP()  ?  pGirderEntry->GetHPStrandIncrement()  : -1.0;
   }
   else
   {
      ATLASSERT(adjType == pgsTypes::asStraight); // Should be only other option

      // Straight strands - ends and harp points are the same
      pGirderEntry->GetStraightAdjustmentLimits(&endTopFace, &endTopLimit, &endBottomFace, &endBottomLimit);

      hpTopLimit = endTopLimit;
      hpBottomLimit = endBottomLimit;

      etf = endTopFace    == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;
      ebf = endBottomFace == pgsTypes::BottomFace ? PGS::Beams::BeamFactory::BeamFace::Bottom : PGS::Beams::BeamFactory::BeamFace::Top;

      htf = etf;
      hbf = ebf;

      // only allow end adjustents if increment is non-negative
      end_increment = pGirderEntry->IsVerticalAdjustmentAllowedStraight() ?  pGirderEntry->GetStraightStrandIncrement() : -1.0;
      hp_increment  = end_increment;
   }

   // create the strand mover
   auto beamFactory = pGirderEntry->GetBeamFactory();
   beamFactory->CreateStrandMover(pGirderEntry->GetDimensions(), Hg, 
                                  etf, endTopLimit, ebf, endBottomLimit, 
                                  htf, hpTopLimit,  hbf, hpBottomLimit, 
                                  end_increment, hp_increment, ppStrandMover);

   ATLASSERT(*ppStrandMover != nullptr);
}

void CBridgeAgentImp::ComputeHpFill(const GirderLibraryEntry* pGdrEntry,IStrandGridFiller* pStrandGridFiller, IIndexArray* pFill, IIndexArray** ppHPfill) const
{
   // Fill for harped strands at harping points can be different than at girder ends
   // if the odd number of strands option is activated
   if ( pGdrEntry->OddNumberOfHarpedStrands() )
   {
      StrandIndexType nStrands;
      pStrandGridFiller->GetStrandCountEx(pFill, &nStrands);

      if (1 < nStrands && nStrands%2 != 0) // if there is more than 1 harped strand and the number of strands is odd
      {
         // we allow, and have, an odd number of strands.

         // we are in business, start alternate fill of hp grid
         CComPtr<IIndexArray> oddHpFill;
         oddHpFill.CoCreateInstance(CLSID_IndexArray);
         IndexType fill_size;
         pFill->get_Count(&fill_size);
         oddHpFill->Reserve(fill_size);

         // put two strands in the first hp location
#if defined _DEBUG
         IndexType first_row;
         pFill->get_Item(0,&first_row);
         ASSERT(first_row == 1); // only one strand at the bottom... but we need it to be 2 for odd fill at top
#endif

         StrandIndexType running_cnt = (pGdrEntry->IsDifferentHarpedGridAtEndsUsed() ? 2 : 1);
         oddHpFill->Add(running_cnt); 

         for (IndexType is = 1; is < fill_size; is++)
         {
            if (running_cnt < nStrands)
            {
               // there are still strands to fill

               StrandIndexType fill_val;
               pFill->get_Item(is, &fill_val);
               
               running_cnt += fill_val;
               
               if (running_cnt <= nStrands)
               {
                  // not at the end yet, just fill it up
                  oddHpFill->Add(fill_val);
               }
               else
               {
                  // we are at the end... add the odd strand
                  if ( pGdrEntry->IsDifferentHarpedGridAtEndsUsed() )
                  {
                     oddHpFill->Add(fill_val-1);
                  }
                  else
                  {
                     oddHpFill->Add(fill_val);
                  }

                  running_cnt--;
               }
            }
            else
            {
               oddHpFill->Add(0);
            }
         }

         // Return with modified grid
         ATLASSERT(running_cnt==nStrands);
         oddHpFill.CopyTo(ppHPfill);
         return;
      }
   }

   // if we get to here, hp grid is same as end
   *ppHPfill = pFill;
   (*ppHPfill)->AddRef();
}

void CBridgeAgentImp::ApplyDebonding(const CPrecastSegmentData* pSegment, IStrandGridModel* pStrandGridModel) const
{
   pStrandGridModel->ClearStraightStrandDebonding();

   const std::vector<CDebondData>& vDebond = pSegment->Strands.GetDebonding(pgsTypes::Straight);
   for ( const auto& debond_data : vDebond)
   {
      // debond data index is in same order as grid fill
      pStrandGridModel->DebondStraightStrandByGridIndex(debond_data.strandTypeGridIdx, debond_data.Length[pgsTypes::metStart], debond_data.Length[pgsTypes::metEnd]);
   }
}

bool CBridgeAgentImp::LayoutPiers()
{
    VALIDATE(GIRDER);

    GET_IFACE(IBridgeDescription, pIBridgeDesc);
    const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   PierIndexType nPiers = pBridgeDesc->GetPierCount();
   for ( PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++ )
   {
      const CPierData2* pPierData = pBridgeDesc->GetPier(pierIdx);

      Float64 H1L, H2L, H1R, H2R;
      Float64 X2L, X1L, X2R, X1R;
      pPierData->GetXBeamDimensions(pgsTypes::stLeft, &H1L, &H2L, &X2L, &X1L);
      pPierData->GetXBeamDimensions(pgsTypes::stRight, &H1R, &H2R, &X2R, &X1R);

      Float64 W1 = pPierData->GetXBeamWidth();

      Float64 HU, W2;
      GetUpperXBeamDimensions(pierIdx, &HU, &W2);

      // Create Cross Beam
      CComPtr<IBridgePier> pier;
      GetGenericBridgePier(pierIdx, &pier);

      CComPtr<IBasicCrossBeam> bxbeam;
      CComPtr<IScallopedCrossBeam> sxbeam;
      CComPtr<IPointDefinedCrossBeam> uxbeam;

      HRESULT hr;
      if (pPierData->GetPierLayoutType() == pgsTypes::pltUserDefined)
      {
          hr = uxbeam.CoCreateInstance(CLSID_PointDefinedCrossBeam);
          pier->putref_CrossBeam(uxbeam);
      }
      else if (pPierData->GetPierLayoutType() == pgsTypes::pltScalloped)
      {
          hr = sxbeam.CoCreateInstance(CLSID_ScallopedCrossBeam);
          pier->putref_CrossBeam(sxbeam);
      }
      else
      {
          hr = bxbeam.CoCreateInstance(CLSID_BasicCrossBeam);
          pier->putref_CrossBeam(bxbeam);
      }

      GET_IFACE(IBridge, pBridge);
      Float64 pierStation = pBridge->GetPierStation(pierIdx);

      CComPtr<IAngle> skewAngle;
      pBridge->GetPierSkew(pierIdx, &skewAngle);
      Float64 skew;
      skewAngle->get_Value(&skew);

      GET_IFACE(IRoadway, pRoadway);
      CComPtr<IPoint2dCollection> deckProfile;
      pRoadway->GetRoadwaySurface(pierStation, skewAngle, &deckProfile);

      const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
      Float64 tDeck;
      if (pDeck->GetDeckType() == pgsTypes::sdtCompositeSIP)
      {
          tDeck = pDeck->GrossDepth + pDeck->PanelDepth;
      }
      else
      {
          tDeck = pDeck->GrossDepth;
      }

      pier->putref_DeckProfile(deckProfile);

      Float64 leftCLO = pBridge->GetLeftInteriorCurbOffset(pierIdx);
      Float64 rightCLO = pBridge->GetRightInteriorCurbOffset(pierIdx);
      pier->put_CurbLineOffset(qcbLeft, leftCLO);
      pier->put_CurbLineOffset(qcbRight, rightCLO);

      // Pier Type (derived from boundary condition)
      pgsTypes::PierType pierType = GetPierType(pierIdx);
      
      pier->put_Type((PierType)pierType);
      
      Float64 OHL, OHR;
      pPierData->GetXBeamOverhangs(&OHL, &OHR);
      
      if (pPierData->GetPierLayoutType() == pgsTypes::pltUserDefined)
      {
          uxbeam->put_H1L(H1L);
          uxbeam->put_H1R(H1R);
          uxbeam->put_X1L(X1L);
          uxbeam->put_X1R(X1R);
          uxbeam->put_W1(W1);
          uxbeam->put_HU(HU);
          uxbeam->put_W2(W2);
          CComPtr<IPoint2dCollection> points;
          points.CoCreateInstance(CLSID_Point2dCollection);
      
          auto vPoints = pPierData->GetPierPointData();
          const Float64 length = OHL + OHR + pPierData->GetColumnSpacingWidth() - X1L - X1R;
          CPierPointData::UpdateEndPoint(vPoints, length, H1R);
          CComPtr<IPoint2d> startPoint;
          startPoint.CoCreateInstance(CLSID_Point2d);
          startPoint->Move(ConvertCrossBeamToPierCoordinate(*pPierData, 0.0),
              GetElevation(*pPierData, ConvertCrossBeamToCurbLineCoordinate(*pPierData, -X1L)) - tDeck - HU - H1L);
          points->Add(startPoint);

          for (const auto& pointData : vPoints)
          {
              CComPtr<IPoint2d> point;
              point.CoCreateInstance(CLSID_Point2d);
              Float64 Xxb = pointData.Get_X();

              Float64 Xp = ConvertCrossBeamToPierCoordinate(*pPierData, Xxb);

              Float64 Xcl = ConvertCrossBeamToCurbLineCoordinate(*pPierData, Xxb + (pointData.IsEndPoint() ? X1R : 0));

              Float64 Ydeck = GetElevation(*pPierData, Xcl);

              point->Move(Xp,
                  Ydeck - pointData.Get_Y()
                  - tDeck
                  - HU);

              points->Add(point);
          }
          uxbeam->SetPoints(points);

      }
      else if (pPierData->GetPierLayoutType() == pgsTypes::pltScalloped)
      {
      
          sxbeam->put_H1L(H1L);
          sxbeam->put_H1R(H1R);
          sxbeam->put_HU(HU);
               
          sxbeam->put_X1L(X1L);
          sxbeam->put_X1R(X1R);
               
          sxbeam->put_W1(W1);
          sxbeam->put_W2(W2);
      
          Float64 RL = pPierData->GetXBeamOverhangRadius(pgsTypes::stLeft);
          Float64 RR = pPierData->GetXBeamOverhangRadius(pgsTypes::stRight);
      
	  	  sxbeam->put_RL(RL);
	  	  sxbeam->put_RR(RR);

          const ColumnIndexType nColumns = pPierData->GetColumnCount();
          for (ColumnIndexType colIdx = 0; colIdx < nColumns; ++colIdx)
          {
              hr = sxbeam->put_ColumnScallopDepth(
                  colIdx, pPierData->GetColumnScallopDepth(colIdx));
              if (FAILED(hr))
                  return false;

              if (colIdx + 1 < nColumns)
              {
                  hr = sxbeam->put_ColumnScallopRadius(
                      colIdx, pPierData->GetColumnScallopRadius(colIdx));
                  if (FAILED(hr))
                      return false;
              }
          }
      
      }
      else
      {
      
          bxbeam->put_H1L(H1L);
          bxbeam->put_H2L(H2L);
          bxbeam->put_H1R(H1R);
          bxbeam->put_H2R(H2R);
          bxbeam->put_HU(HU);
      
          bxbeam->put_X2L(X2L);
          bxbeam->put_X1L(X1L);
          bxbeam->put_X2R(X2R);
          bxbeam->put_X1R(X1R);
      
          bxbeam->put_W1(W1);
          bxbeam->put_W2(W2);

      }
      
      
      //
      // Bearing Layout
      //
      CComPtr<IBearingLayout> bearingLayout;
      bearingLayout.CoCreateInstance(CLSID_BearingLayout);
      pier->putref_BearingLayout(bearingLayout);
      
      //
      // Column Layout
      //
      CComPtr<IColumnLayout> columnLayout;
      columnLayout.CoCreateInstance(CLSID_ColumnLayout);
      columnLayout->put_Overhang(qcbLeft, OHL);
      columnLayout->put_Overhang(qcbRight, OHR);
      
      ColumnIndexType nColumns = GetColumnCount(pierIdx);
      SpacingIndexType nSpaces = nColumns - 1;
      columnLayout->put_Uniform(VARIANT_FALSE);
      columnLayout->put_ColumnCount(nColumns);
      for (SpacingIndexType spaceIdx = 0; spaceIdx < nSpaces; spaceIdx++)
      {
          Float64 space = pPierData->GetColumnSpacing(spaceIdx);
          columnLayout->put_Spacing(spaceIdx, space);
      }
      
      for (ColumnIndexType colIdx = 0; colIdx < nColumns; colIdx++)
      {
      
	  	const auto& columnData = pPierData->GetColumnData(colIdx);
	  	CColumnData::ColumnHeightMeasurementType colMeasurementType = columnData.GetColumnHeightMeasurementType();
	  	Float64 h = columnData.GetColumnHeight();
      
          CComPtr<IColumn> column;
          columnLayout->get_Column(colIdx, &column);
      
          if (colMeasurementType == CColumnData::chtHeight)
          {
              column->put_Height(h);
          }
          else
          {
              column->put_BaseElevation(h);
          }
      }
      
      // Set the reference column.
      pgsTypes::OffsetMeasurementType refColMeasure;
      ColumnIndexType refColIdx;
      Float64 refColOffset;
      
      pPierData->GetTransverseOffset(&refColIdx, &refColOffset, &refColMeasure);
           
      if (refColMeasure == pgsTypes::omtBridge)
      {
          // the reference column needs to be measured from the alignment
	  	Float64 blo = pBridge->GetAlignmentOffset();
          refColOffset += blo;
      }
      columnLayout->SetReferenceColumn(refColIdx, refColOffset);
      
      pier->putref_ColumnLayout(columnLayout);
      if (uxbeam)
      {
          auto vPoints = pPierData->GetPierPointData();
          CPierPointData::UpdateEndPoint(vPoints,
              OHL + OHR + pPierData->GetColumnSpacingWidth() - X1L - X1R, H1R);
          for (IndexType idx = 0; idx < vPoints.size(); ++idx)
          {
             hr = uxbeam->SetTransition(idx,
                static_cast<CrossBeamTransition>(vPoints[idx].GetTransitionType()), vPoints[idx].GetRadius());
             if (FAILED(hr)) return false;
          }
      }
      
   }

   return true;
}
