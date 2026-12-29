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

// EffectiveFlangeWidthTool.cpp : Implementation of CEffectiveFlangeWidthTool
#include "stdafx.h"
#include "BridgeAgent.h"
#include "FlangeWidthCalculator.h"
#include "BridgeHelpers.h"
#include <MathEx.h>


#include <EAF\EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace\BeamFactory.h>
#include <IFace\Project.h>
#include <EAF/EAFStatusCenter.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\BridgeDescription2.h>
#include <PgsExt\StatusItem.h>
#include <PsgLib\GirderLabel.h>
#include <psgLib/GirderLibraryEntry.h>

#include <MfcTools\Exceptions.h>
#include <PsgLib\PGSExceptions.h>

#include <PgsExt/ReportPointOfInterest.h>
#include <GenericBridgeModel/BridgePlanGeometry.h>
#include <GeomModel/ShapeProperties.h>

using namespace WBFL::Reporter;
using WBFL::GenericBridge::Bridge;
using WBFL::GenericBridge::BridgeSide;
using Position = WBFL::GenericBridge::SuperstructureMember::Position;
using WBFL::GenericBridgeTools::EffectiveFlangeWidth;


/////////////////////////////////////////////////////////////////////////////
// CEffectiveFlangeWidthTool
CFlangeWidthCalculator::CFlangeWidthCalculator(std::weak_ptr<WBFL::EAF::Broker> pBroker, StatusGroupIDType statusGroupID) :
   m_pBroker(std::move(pBroker)), m_StatusGroupID(statusGroupID)
{

   // Register status callbacks that we want to use
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IEAFStatusCenter,pStatusCenter);
   m_scidInformationalWarning        = pStatusCenter->RegisterCallback(std::make_shared<pgsInformationalStatusCallback>(WBFL::EAF::StatusSeverityType::Warning));
   m_scidBridgeDescriptionError      = pStatusCenter->RegisterCallback(std::make_shared<pgsBridgeDescriptionStatusCallback>(WBFL::EAF::StatusSeverityType::Error));
   m_scidEffectiveFlangeWidthWarning = pStatusCenter->RegisterCallback(std::make_shared<pgsEffectiveFlangeWidthStatusCallback>(WBFL::EAF::StatusSeverityType::Warning));
   m_scidEffectiveFlangeWidthInfo    = pStatusCenter->RegisterCallback(std::make_shared<pgsEffectiveFlangeWidthStatusCallback>(WBFL::EAF::StatusSeverityType::Information));
}









CFlangeWidthCalculator::TributaryWidth CFlangeWidthCalculator::GetTributaryWidths(const Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const
{
   CSegmentKey segmentKey = GetSegmentKey(gdrID);
   segmentKey.segmentIndex = segIdx;

   auto broker = m_pBroker.lock();
   GET_IFACE2(broker, IIntervals,pIntervals);
   IntervalIndexType compositeIntervalIdx = pIntervals->GetLastCompositeInterval();

   SSMbrIntervalKey key(compositeIntervalIdx,gdrID,segIdx,Xs);
   const auto found = m_TFW.find(key);
   if ( found != m_TFW.end() )
   {
      return found->second;
   }
   else
   {
      GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
      const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      pgsTypes::SupportedBeamSpacing beamSpacing = pBridgeDesc->GetGirderSpacingType();
      if ( IsSpreadSpacing(beamSpacing) )
      {
         // the bridge uses spread girders... the WBFL::GenericBridgeTools knows how to deal with this
         const auto width = WBFL::GenericBridgeTools::BridgePlanGeometry(bridge).GetTributaryWidth(gdrID, { segIdx, Xs });
         const TributaryWidth tw{ width.Left, width.Right };
         m_TFW.emplace(key, tw);
         return tw;
      }
      else
      {
         // the bridge uses adjacent girders... tributary width is simply the width of the girder + half
         // the joint spacing on either side.
         pgsPointOfInterest poi(segmentKey,Xs);
         GET_IFACE2(broker,IGirder,pGirder);

         Float64 topWidth, leftTopWidth, rightTopWidth;
         Float64 botWidth, leftBotWidth, rightBotWidth;
         topWidth = pGirder->GetTopWidth(poi, &leftTopWidth, &rightTopWidth);
         botWidth = pGirder->GetBottomWidth(poi, &leftBotWidth, &rightBotWidth);

         const auto position = bridge.GetMember(gdrID).GetPosition();

         const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
         GirderIndexType nGirders = pGroup->GetGirderCount();

         Float64 width;
         if ( position == Position::LeftExterior )
         {
            // Exterior Girder
            // for exterior girders, the deck only goes to the edge of the top flange on the exterior side
            // on the interior side, the width is the governing of the top and bottom widths.

            // squint really hard below and you'll see a box beam here that has a bottom width greater than
            // the top width.

            //     w top/2    w bot/2
            //   |<-------->|<------->|
            //   |      trib width    |
            //   |<------------------>|
            //   ==================== |
            //    ||              ||  |
            //    ||              ||  |
            //    ||              ||  |
            //    ||              ||  |
            //    ||              ||  |
            //  ======================|

            width = leftTopWidth + Max(rightTopWidth,rightBotWidth);
         }
         else if (position == Position::RightExterior)
         {
            width = rightTopWidth + Max(leftTopWidth,leftBotWidth);
         }
         else
         {
            // interior girder
            width = Max(topWidth,botWidth);
         }

         // deal with joints
         Float64 leftJoint  = 0.0;
         Float64 rightJoint = 0.0;

         if ( IsJointSpacing(beamSpacing) )
         {
            // The joint width is stored as the "girder spacing".
            SpacingIndexType nSpaces = nGirders-1;
            SpacingIndexType leftSpaceIdx = segmentKey.girderIndex-1;
            SpacingIndexType rightSpaceIdx = segmentKey.girderIndex;

            Float64 leftJointStart, leftJointEnd, rightJointStart, rightJointEnd;
            if ( leftSpaceIdx == INVALID_INDEX )
            {
               leftJointStart = 0;
               leftJointEnd   = 0;
            }
            else
            {
               leftJointStart = pGroup->GetPier(pgsTypes::metStart)->GetGirderSpacing(pgsTypes::Ahead)->GetGirderSpacing(leftSpaceIdx);
               leftJointEnd   = pGroup->GetPier(pgsTypes::metEnd)->GetGirderSpacing(pgsTypes::Back)->GetGirderSpacing(leftSpaceIdx);
            }

            if ( nSpaces-1 < rightSpaceIdx )
            {
               rightJointStart = 0;
               rightJointEnd   = 0;
            }
            else
            {
               rightJointStart = pGroup->GetPier(pgsTypes::metStart)->GetGirderSpacing(pgsTypes::Ahead)->GetGirderSpacing(rightSpaceIdx);
               rightJointEnd   = pGroup->GetPier(pgsTypes::metEnd  )->GetGirderSpacing(pgsTypes::Back )->GetGirderSpacing(rightSpaceIdx);
            }

            GET_IFACE2(broker,IBridge,pBridge);
            Float64 gdr_length = pBridge->GetSegmentLength(segmentKey);

            leftJoint  = LinInterp(Xs, leftJointStart,  leftJointEnd,  gdr_length);
            rightJoint = LinInterp(Xs, rightJointStart, rightJointEnd, gdr_length);
         }

         ATLASSERT( !IsZero(width) );


         const TributaryWidth tw{ (leftJoint + width)/2, (rightJoint + width)/2 };
         m_TFW.emplace(key, tw);
         return tw;
      }
   }

}




const EffectiveFlangeWidth& CFlangeWidthCalculator::GetLimits(const Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const
{
   PRECONDITIONX(!m_bUseTribWidth, _T("the effective flange width isn't calculated"));
   CSegmentKey segmentKey = GetSegmentKey(gdrID); // the segment index is always 0, so this is more like getting a girder key
   segmentKey.segmentIndex = segIdx;
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IPointOfInterest, pPoi);
   const IndexType deckCastingRegionIdx = pPoi->GetDeckCastingRegion(pgsPointOfInterest(segmentKey, Xs));
   CHECK(deckCastingRegionIdx != INVALID_INDEX);
   GET_IFACE2(broker,IIntervals,pIntervals);
   const SSMbrIntervalKey key(pIntervals->GetCompositeDeckInterval(deckCastingRegionIdx),gdrID,segIdx,Xs);
   auto found = m_Limits.find(key);
   if ( found == m_Limits.end() ) found = m_Limits.emplace(key, EffectiveFlangeWidth(bridge, gdrID, { segIdx, Xs })).first;
   return found->second;
}

CFlangeWidthCalculator::Details CFlangeWidthCalculator::GetDetails(const Bridge& bridge, GirderIDType gdrID, SegmentIndexType segIdx, Float64 Xs) const
{
   CSegmentKey segmentKey = GetSegmentKey(gdrID);
   segmentKey.segmentIndex = segIdx;

   // is this an exterior girder?
   const auto& member = bridge.GetMember(gdrID);
   const auto position = member.GetPosition();
   const bool bIsExteriorGirder = position != Position::Interior;

   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IPointOfInterest,pPoi);
   pgsPointOfInterest poi(pPoi->GetPointOfInterest(segmentKey,Xs));

   CSpanKey spanKey;
   Float64 Xspan;
   pPoi->ConvertPoiToSpanPoint(poi,&spanKey,&Xspan);

   // Computes effective flange width, retaining details of calculation per LRFD 4.6.2.6.1
   if ( m_bUseTribWidth || WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= WBFL::LRFD::BDSManager::GetEdition() )
   {
      GET_IFACE2(broker,IBridge,pBridge);
      GET_IFACE2(broker,IEffectiveFlangeWidth, pIEffFW);
      GET_IFACE2_NOCHECK(broker,IEAFStatusCenter,pStatusCenter);

      if ( pIEffFW->IgnoreEffectiveFlangeWidthLimits() )
      {
         std::_tostringstream os;
         os << "Limitations on effective flange width calculations defined in LRFD 4.6.2.6.1 have been ignored" << std::endl;
         pStatusCenter->Add(std::make_shared<pgsEffectiveFlangeWidthStatusItem>(m_StatusGroupID, m_scidEffectiveFlangeWidthInfo, os.str().c_str()));
      }

      // start by checking applicability of the method
      // 2.0 <= L/S (span length over girder spacing)
      // Largest skew in the bridge <= 75(deg)... skew measured relative to centerline of girder!!!!
      // Overhang <= S/2

      // If Overhang > S/2, then limit amount of overhang to S/2 and don't use traffic barrier stiffness
      // (See C4.6.2.6.1, last paragraph on page 4-52... since provisions were developed for overhangs
      // < S/2, we will limit the overhang to S/2 for purposes for this calculation).

      PierIndexType startPierIdx = spanKey.spanIndex;
      PierIndexType endPierIdx   = startPierIdx + 1;
      GirderIndexType nGirders = pBridge->GetGirderCountBySpan(spanKey.spanIndex);

      bool bOverhangCheckFailed = false;

      // get tributary width
      auto [twLeft, twRight] = GetTributaryWidths(bridge, gdrID, segIdx, Xs);
      Float64 wTrib = twLeft + twRight;
      Float64 Scut2 = (position == Position::LeftExterior ? twRight : twLeft); // 1/2 of girder spacing at Xs

      // store unmodified geometric deck overhang if we are exterior
      Float64 deckOverhang;
      if (position == Position::LeftExterior)
      {
         deckOverhang = twLeft;
      }
      else if (position == Position::RightExterior)
      {
         deckOverhang = twRight;
      }
      else
      {
         deckOverhang = 0.0;
      }

      if ( 1 < nGirders )
      {
         // Only need to check L/S once for a segment
         if (m_LsChecks.end() == m_LsChecks.find(segmentKey))
         {
            // get span length
            Float64 L = pBridge->GetSpanLength(spanKey);

            pgsPointOfInterest poiStartPier = pPoi->GetPierPointOfInterest(segmentKey,startPierIdx);
            pgsPointOfInterest poiEndPier   = pPoi->GetPierPointOfInterest(segmentKey,endPierIdx);

            // Girder spacing normal to the CL girder. For an interior girder this is the tributary width. The tributary width
            // of an exterior girder has the overhang on one side, which isn't girder spacing, so use twice the interior side.
            auto get_spacing = [&](const pgsPointOfInterest& poiPier)
            {
               const auto [left, right] = GetTributaryWidths(bridge, gdrID, poiPier.GetSegmentKey().segmentIndex, poiPier.GetDistFromStart());
               return (position == Position::LeftExterior ? 2 * right : (position == Position::RightExterior ? 2 * left : left + right));
            };
            Float64 S1 = get_spacing(poiStartPier);
            Float64 S2 = get_spacing(poiEndPier);

            Float64 Smax = Max(S1,S2);

	         if ( !pIEffFW->IgnoreEffectiveFlangeWidthLimits() && L/Smax < 2.0 )
	         {
               //  ratio of span length to girder spacing is out of range
               std::_tostringstream os;
               os << "The ratio of span length to girder spacing (L/S) is less than 2. The effective flange width cannot be computed (LRFD 4.6.2.6.1 and C4.6.2.6.1)" << std::endl;

               pStatusCenter->Add(std::make_shared<pgsEffectiveFlangeWidthStatusItem>(m_StatusGroupID, m_scidEffectiveFlangeWidthWarning, os.str().c_str()));

               os << "See Status Center for Details";
               PGS_THROW_UNWIND(RefinedAnalysisRequired, os.str());
	         }

            m_LsChecks.insert(segmentKey);
         }

         // check overhang spacing if it is a CIP or SIP deck
	      // overlay decks don't have overhangs
	      if ( bIsExteriorGirder && !IsOverlayDeck(pBridge->GetDeckType()) && !pIEffFW->IgnoreEffectiveFlangeWidthLimits())
	      {
            // Overhang distance for our purposes if from CL exterior web to edge of deck
            GET_IFACE2(broker,IGirder,pGirder);
	         Float64 trib_width_adjustment  = pGirder->GetCL2ExteriorWebDistance(poi);
	         Float64 left_overhang  = twLeft  - trib_width_adjustment;
	         Float64 right_overhang = twRight - trib_width_adjustment;

            if (  (position == Position::LeftExterior  && IsLT(Scut2,left_overhang)) || 
	               (position == Position::RightExterior && IsLT(Scut2,right_overhang)) )
	         {
	            bOverhangCheckFailed = true;

	            // force tributary area to be S/2
	            if ( position == Position::LeftExterior ) 
               {
	               twLeft = Scut2 + trib_width_adjustment;
               }
		         else if ( position == Position::RightExterior )
               {
	               twRight = Scut2 + trib_width_adjustment;
               }
	
	            // overhang is too big
	            std::_tostringstream os;
	            os << SEGMENT_LABEL(segmentKey) << _T(": The deck overhang exceeds S/2. The overhang is taken to be equal to S/2 for purposes of computing the effective flange width and the effect of structurally continuous barriers has been ignored. (LRFD 4.6.2.6.1 and C4.6.2.6.1)") << std::endl;
	            pStatusCenter->Add(std::make_shared<pgsInformationalStatusItem>(m_StatusGroupID, m_scidInformationalWarning, os.str().c_str()));
	
	            wTrib = twLeft + twRight;
	         }
	      }
	
         if ( !pIEffFW->IgnoreEffectiveFlangeWidthLimits() )
         {
            // check maximum skew angle... AASHTO defines the skew angle as...
            // The largest skew angle (theta) in the BRIDGE SYSTEM where (theta)
            // is the angle of a bearing line measured relative to a normal to
            // the centerline of a longitudinal component
            if (!m_bMaxSkewAngleComputed)
            {
               // the max skew angle for the BRIDGE SYSTEM only needs to be
               // computed once. Compute it and cache it
               Float64 maxSkew = 0;
               PierIndexType nPiers = pBridge->GetPierCount();
               for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
               {
                  CComPtr<IDirection> pierDirection;
                  pBridge->GetPierDirection(pierIdx, &pierDirection);

                  SpanIndexType spanIndex = pierIdx;
                  if (nPiers - 1 == pierIdx) // at the last pier... use the previous span index
                  {
                     spanIndex -= 1;
                  }

                  bool bIsBoundaryPier = pBridge->IsBoundaryPier(pierIdx);

                  GroupIndexType groupIdx = pBridge->GetGirderGroupIndex(spanIndex);
                  GirderIndexType nGirders = pBridge->GetGirderCount(groupIdx);
                  for (GirderIndexType gdr = 0; gdr < nGirders; gdr++)
                  {
                     std::vector<CSegmentKey> vSegmentKeys;
                     if (bIsBoundaryPier)
                     {
                        CSegmentKey backSegmentKey, aheadSegmentKey;
                        pBridge->GetSegmentsAtPier(pierIdx, gdr, &backSegmentKey, &aheadSegmentKey);
                        if (backSegmentKey.segmentIndex != INVALID_INDEX)
                        {
                           vSegmentKeys.push_back(backSegmentKey);
                        }

                        if (aheadSegmentKey.segmentIndex != INVALID_INDEX)
                        {
                           vSegmentKeys.push_back(aheadSegmentKey);
                        }
                     }
                     else
                     {
                        pgsTypes::PierSegmentConnectionType bc = pBridge->GetPierSegmentConnectionType(pierIdx);
                        if (IsSegmentContinuousOverPier(bc))
                        {
                           vSegmentKeys.emplace_back(pBridge->GetSegmentAtPier(pierIdx, CGirderKey(groupIdx, gdr)));
                        }
                        else
                        {
                           CSegmentKey backSegmentKey, aheadSegmentKey;
                           pBridge->GetSegmentsAtPier(pierIdx, gdr, &backSegmentKey, &aheadSegmentKey);
                           ATLASSERT(backSegmentKey.segmentIndex != INVALID_INDEX);
                           ATLASSERT(aheadSegmentKey.segmentIndex != INVALID_INDEX);
                           vSegmentKeys.push_back(backSegmentKey);
                           vSegmentKeys.push_back(aheadSegmentKey);
                        }
                     }


                     for (const auto& thisSegmentKey : vSegmentKeys)
                     {
                        CComPtr<IDirection> girderDirection;
                        pBridge->GetSegmentBearing(thisSegmentKey, &girderDirection);

                        CComPtr<IDirection> girderNormal;
                        girderDirection->Increment(CComVariant(PI_OVER_2), &girderNormal);

                        CComPtr<IAngle> angle;
                        girderNormal->AngleBetween(pierDirection, &angle);

                        Float64 angle_value;
                        angle->get_Value(&angle_value);

                        if (M_PI < angle_value)
                        {
                           angle_value = TWO_PI - angle_value;
                        }

                        maxSkew = Max(maxSkew, angle_value);
                     }
                  }
               }
               m_bMaxSkewAngleComputed = true;
               m_MaxSkewAngle = maxSkew;
            }

	         if ( 75.*M_PI/180. < m_MaxSkewAngle )
	         {
	            // skew is too large
	            std::_tostringstream os;
	            os << "The maximum skew angle in the bridge system exceeds the limit of 75 degrees for computing effective flange width (LRFD 4.6.2.6.1)" << std::endl;
   	
	            pStatusCenter->Add(std::make_shared<pgsBridgeDescriptionStatusItem>(m_StatusGroupID, m_scidBridgeDescriptionError, pgsBridgeDescriptionStatusItem::General, os.str().c_str()));
   	
	            os << "See Status Center for Details";
	            PGS_THROW_UNWIND(RefinedAnalysisRequired, os.str());
   	
	         }
         }
      }


      // Figure out if it is an exterior girder and if so, if the barrier is structurally continuous.
      // If the barrier is structurally continuous extend the effective flange width by Ab/(2ts)
      Float64 wAdd = 0;


      Float64 Ab = 0;
      Float64 ts = 0;
      bool bIsStructurallyContinuous = false;
      // is it an exterior girder?
      if ( bIsExteriorGirder )
      {
         // left or right exterior girder... get the barrier
         const auto& barrier = bridge.GetRailingSystem(position == Position::LeftExterior ? BridgeSide::Left : BridgeSide::Right)->GetExteriorBarrier();

         // is it structurally continuous, and don't add if overhang > S/2
         bIsStructurallyContinuous = barrier.IsStructurallyContinuous();
         if ( bIsStructurallyContinuous && !bOverhangCheckFailed )
         {
            // This is for an exterior girder - strength and flexure. We only want the exterior barrier if it's marked applicable
            Ab = barrier.GetShape().GetProperties().GetArea();

            // if there is a deck, get the slab thickness
            if ( bridge.GetDeck() )
            {
               ts = bridge.GetStructuralDeckDepth();
            }
            else
            {
               ATLASSERT(false); // should never get here... there is no effective flange width if there isn't a deck

               // but just incase... use the top flange thickness


               // otherwise, use the thickness of the top flange of the girder (this is a decked girder)
               pgsPointOfInterest poi(segmentKey,Xs);

               GET_IFACE2(broker,IGirder,pGirder);
               ts = pGirder->GetMinTopFlangeThickness(poi);
            }

            // amount to be added to tributary width
            ATLASSERT( !IsZero(ts) );
            wAdd = Ab/(2*ts);
         }
      }

      Details details;
      details.Ab = Ab;
      details.ts = ts;
      details.bContinuousBarrier = bIsStructurallyContinuous;
      details.Tributary = { twLeft, twRight };
      details.DeckOverhang = deckOverhang;
      details.Width = wTrib + wAdd;
      return details;
   }
   else
   {
      // LRFD version is before FourthEditionWith2008Interims

      GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
      const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      pgsTypes::SupportedBeamSpacing beamSpacing = pBridgeDesc->GetGirderSpacingType();
      if ( IsSpreadSpacing(beamSpacing) )
      {
         // Spread girders

         // get the effective flange width
         Details details;
         details.Limits = &GetLimits(bridge, gdrID, segIdx, Xs);
         details.Width = details.Limits->GetWidth();

         // exterior girders - must take half of interior and add 
         GET_IFACE2_NOCHECK(broker,IBridge,pBridge); // doesn't get used if bIsExteriorGirder is false
         if ( bIsExteriorGirder && 2 < pBridge->GetGirderCount(segmentKey.groupIndex))
         {
            const auto adjGdrID = position == Position::LeftExterior ? member.GetRightID() : member.GetLeftID();
            details.Width = (details.Width + GetLimits(bridge, adjGdrID, segIdx, Xs).GetWidth())/2.0;
         }
         return details;
      }
      else
      {
         // adjacent girders (not spread spacing)
         // Just get the tributary width and be done with it
         Details details;
         details.Tributary = GetTributaryWidths(bridge, gdrID, segIdx, Xs);
         details.Width = details.Tributary.GetWidth();
         return details;
      }
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth(const Bridge& bridge,const CGirderKey& girderKey,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridge,pBridge);

   bool bInterior = pBridge->IsInteriorGirder(girderKey);

   GirderIDType gdrID = GetSuperstructureMemberID(girderKey);

   SegmentIndexType nSegments = pBridge->GetSegmentCount(girderKey);
   for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
   {
      if ( 1 < nSegments )
      {
         Paragraph* pPara = new Paragraph(StyleManager::GetSubheadingStyle());
         *pChapter << pPara;
         *pPara << _T("Segment ") << LABEL_SEGMENT(segIdx) << rptNewLine;
      }

      CSegmentKey segmentKey(girderKey,segIdx);

      if ( bInterior )
      {
         ReportEffectiveFlangeWidth_InteriorGirder(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
      }
      else
      {
         ReportEffectiveFlangeWidth_ExteriorGirder(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
      }
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_InteriorGirder(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IIntervals,pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();

   GET_IFACE2(broker,IGirder,pGirder);
   if ( pGirder->IsPrismatic(liveLoadIntervalIdx,segmentKey) )
   {
      ReportEffectiveFlangeWidth_InteriorGirder_Prismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
   else
   {
      ReportEffectiveFlangeWidth_InteriorGirder_Nonprismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_InteriorGirder_Prismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   std::_tstring strImagePath(StyleManager::GetImagePath());

   INIT_UV_PROTOTYPE( LengthUnitValue,    xdim,     pDisplayUnits->GetSpanLengthUnit(),      true );
   INIT_UV_PROTOTYPE( LengthUnitValue,    xdim2,    pDisplayUnits->GetComponentDimUnit(),    true );

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;

   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridge,  pBridge);
   GET_IFACE2(broker,IPointOfInterest,pPoi);

   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_SPAN,&vPoi);
   ATLASSERT(vPoi.size() == 1);
   const pgsPointOfInterest& poi( vPoi.front() );

   const auto efw = GetDetails(bridge, gdrID, segmentKey.segmentIndex, poi.GetDistFromStart());

   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetInteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   if ( efw.Limits )
    {
       Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
       Float64 effSpanLength;
       effSpanLength = efw.Limits->GetSpanLength();
       tSlab = efw.Limits->GetSlabDepth();

       FlangeIndexType count;
       count = efw.Limits->GetFlanges().size();

       *pPara << rptNewLine;
       *pPara << _T("Effective flange width is the least of: ") << rptNewLine;
       *pPara << symbol(DOT) << _T(" One-quarter of the effective span length (") << Sub2(_T("w"),_T("1")) << _T(")") << rptNewLine;
       *pPara << symbol(DOT) << _T(" 12 times the average thickness of the slab, plus the greater of the web thickness");
       *pPara << _T(" OR one-half the width of the top flange of the girder (") << Sub2(_T("w"),_T("2")) << _T(")") << rptNewLine;
       *pPara << symbol(DOT) << _T(" The average spacing of adjacent beams (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
       *pPara << rptNewLine;

       if ( 1 < count )
       {
          *pPara << Sub2(_T("w"),_T("2")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("2")) << _T(" for each web") << rptNewLine;
          *pPara << Sub2(_T("w"),_T("3")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("3")) << _T(" for each web") << rptNewLine << rptNewLine;
       }

       (*pPara) << Sub2(_T("w"),_T("1")) << _T(" = (0.25)(") << xdim.SetValue(effSpanLength) << _T(") = ");
       (*pPara) << xdim.SetValue(0.25*effSpanLength) << _T(" = ") << xdim2.SetValue(0.25*effSpanLength) << rptNewLine;

       for ( FlangeIndexType flangeIdx = 0; flangeIdx < count; flangeIdx++ )
       {
          const auto& flange = efw.Limits->GetFlanges()[flangeIdx];
          tWeb = flange.WebThickness;
          wFlange = flange.Width;
          lSpacing = flange.SlabWidth.Left;
          rSpacing = flange.SlabWidth.Right;

          if ( 1 < count )
          {
             (*pPara) << rptNewLine << _T("Web ") << FlangeIndexType(flangeIdx+1) << rptNewLine;
          }

          (*pPara) << Sub2(_T("w"),_T("2")) << _T(" = (12.0)(") << xdim2.SetValue(tSlab) << _T(") + greater of [ ");
          (*pPara) << xdim2.SetValue(tWeb) << _T(" : (0.5)(");
          (*pPara) << xdim2.SetValue(wFlange) << _T(") ] = ");
          (*pPara) << xdim2.SetValue( 12*tSlab + Max(tWeb,0.5*wFlange) ) << rptNewLine;

          (*pPara) << Sub2(_T("w"),_T("3")) << _T(" = (") << xdim.SetValue(lSpacing*2) << _T(" + ");
          (*pPara) << xdim.SetValue(rSpacing*2) << _T(")/2 = ");
          (*pPara) << xdim.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
          (*pPara) << _T(" = ") << xdim2.SetValue(lSpacing+rSpacing) << rptNewLine;
       }

       Float64 effFlangeWidth;
       effFlangeWidth = efw.Limits->GetWidth();
       (*pPara) << rptNewLine << _T("Effective Flange Width = ") << xdim2.SetValue(effFlangeWidth) << rptNewLine;
    }
   else
   {
      GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
      if ( IsSpreadSpacing(pIBridgeDesc->GetGirderSpacingType()) )
      {
         *pPara << _T("Effective flange width is measured at top CL girder and is taken as one-half the distance to the adjacent girder on each side of the component") << rptNewLine;
         *pPara << _T("Left Tributary Width = ") << xdim.SetValue(efw.Tributary.Left*2) << rptNewLine;
         *pPara << _T("Right Tributary Width = ") << xdim.SetValue(efw.Tributary.Right*2) << rptNewLine;
         *pPara << _T("Effective Flange Width = ") << xdim.SetValue(efw.Width) << _T(" = ") << xdim2.SetValue(efw.Width) << rptNewLine;
      }
      else
      {
         *pPara << _T("Effective flange width is measured at top CL girder and is taken as the girder width") << rptNewLine;
         *pPara << _T("Effective Flange Width = ") << xdim.SetValue(efw.Width) << _T(" = ") << xdim2.SetValue(efw.Width) << rptNewLine;
      }
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_InteriorGirder_Nonprismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IGirder,pGirder);
   MatingSurfaceIndexType nWebs = pGirder->GetMatingSurfaceCount(segmentKey);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;

   GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   bool use_tributary_width = DoUseTributaryWidth( pBridgeDesc);

   Table* table;
   GET_IFACE2(broker,IBridge,pBridge);

   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetInteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   if ( use_tributary_width )
   {
      *pPara << _T("Effective flange width is measured at top CL girder and is taken as one-half the distance to the adjacent girder on each side of the component") << rptNewLine;
      table = StyleManager::CreateDefaultTable(4,_T(""));
   }
   else
   {
      if ( 1 < nWebs )
      {
         *pPara << _T("LRFD 4.6.2.6.1 and  C4.6.2.6.1") << rptNewLine;
         *pPara << _T("For open boxes, the effective flange width of each web should be determined as though each web was an individual supporting element.") << rptNewLine;
      }
      else
      {
         *pPara << _T("LRFD 4.6.2.6.1") << rptNewLine;
      }

      *pPara << rptNewLine;
      *pPara << _T("Effective flange width is measured at top CL girder and is the least of: ") << rptNewLine;
      *pPara << symbol(DOT) << _T(" One-quarter of the effective span length (") << Sub2(_T("w"),_T("1")) << _T(")") << rptNewLine;
      *pPara << symbol(DOT) << _T(" 12 times the average thickness of the slab, plus the greater of the web thickness");
      *pPara << _T(" OR one-half the width of the top flange of the girder (") << Sub2(_T("w"),_T("2")) << _T(")") << rptNewLine;
      *pPara << symbol(DOT) << _T(" The average spacing of adjacent beams (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
      *pPara << rptNewLine;

      if ( 1 < nWebs )
      {
         *pPara << Sub2(_T("w"),_T("2")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("2")) << _T(" for each web") << rptNewLine;
         *pPara << Sub2(_T("w"),_T("3")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("2")) << _T(" for each web") << rptNewLine << rptNewLine;
      }
      
      table = StyleManager::CreateDefaultTable(2,_T(""));
   }

   *pPara << table;


   (*table)(0,0) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),   LengthUnitTag, pDisplayUnits->GetSpanLengthUnit() );

   if ( use_tributary_width )
   {
      (*table)(0,1) << COLHDR(_T("Left Spacing"),LengthUnitTag,pDisplayUnits->GetComponentDimUnit());
      (*table)(0,2) << COLHDR(_T("Right Spacing"),LengthUnitTag,pDisplayUnits->GetComponentDimUnit());
      (*table)(0,3) << COLHDR(_T("Effective Flange Width"),LengthUnitTag,pDisplayUnits->GetComponentDimUnit());
   }
   else
   {
      (*table)(0,1) << _T("");
      table->SetColumnWidth(1,5.0);
   }

   INIT_UV_PROTOTYPE( rptPointOfInterest, location,   pDisplayUnits->GetSpanLengthUnit(),   false );
   INIT_UV_PROTOTYPE( LengthUnitValue, xdim,   pDisplayUnits->GetComponentDimUnit(),   false );

   GET_IFACE2(broker,IPointOfInterest,pPoi);
   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_SPAN, &vPoi);

   RowIndexType row = table->GetNumberOfHeaderRows();
   for( const pgsPointOfInterest& poi : vPoi)
   {
      ATLASSERT(poi.GetSegmentKey() == segmentKey);

      const auto efw = GetDetails(bridge, gdrID, segmentKey.segmentIndex, poi.GetDistFromStart());

      (*table)(row,0) << location.SetValue( POI_SPAN, poi );
      if ( efw.Limits )
      {
         ReportEffectiveFlangeWidth_InteriorGirderRow(efw.Limits,row,table,pDisplayUnits);
      }
      else
      {
         (*table)(row,1) << xdim.SetValue(efw.Tributary.Left);
         (*table)(row,2) << xdim.SetValue(efw.Tributary.Right);
         (*table)(row,3) << xdim.SetValue(efw.Width);
      }

      row++;
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_InteriorGirderRow(const EffectiveFlangeWidth* details,RowIndexType row,Table* table,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   INIT_UV_PROTOTYPE( LengthUnitValue, spanLength, pDisplayUnits->GetSpanLengthUnit(),   true  );
   INIT_UV_PROTOTYPE( LengthUnitValue, length,     pDisplayUnits->GetComponentDimUnit(), true  );

   Float64 effSpanLength;
   effSpanLength = details->GetSpanLength();
   (*table)(row,1) << Sub2(_T("w"),_T("1")) << _T(" = (0.25)(") << spanLength.SetValue(effSpanLength) << _T(") = ");
   (*table)(row,1) << spanLength.SetValue(0.25*effSpanLength) << _T(" = ") << length.SetValue(0.25*effSpanLength) << rptNewLine;

   FlangeIndexType count;
   count = details->GetFlanges().size();

   for ( FlangeIndexType flangeIdx = 0; flangeIdx < count; flangeIdx++ )
   {
      if ( 1 < count )
      {
         (*table)(row,1) << rptNewLine << _T("Top Flange ") << FlangeIndexType(flangeIdx + 1) << rptNewLine;
      }

      Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
      tSlab = details->GetSlabDepth();
      const auto& flange = details->GetFlanges()[flangeIdx];
      tWeb = flange.WebThickness;
      wFlange = flange.Width;
      lSpacing = flange.SlabWidth.Left;
      rSpacing = flange.SlabWidth.Right;
      (*table)(row,1) << Sub2(_T("w"),_T("2")) << _T(" = (12.0)(") << length.SetValue(tSlab) << _T(") + greater of [ ");
      (*table)(row,1) << length.SetValue(tWeb) << _T(" : (0.5)(");
      (*table)(row,1) << length.SetValue(wFlange) << _T(") ] = ");
      (*table)(row,1) << length.SetValue( 12*tSlab + Max(tWeb,0.5*wFlange) ) << rptNewLine;

      (*table)(row,1) << Sub2(_T("w"),_T("3")) << _T(" = (") << spanLength.SetValue(lSpacing*2) << _T(" + ");
      (*table)(row,1) << spanLength.SetValue(rSpacing*2) << _T(")/2 = ");
      (*table)(row,1) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
      (*table)(row,1) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
   }

   Float64 effFlangeWidth;
   effFlangeWidth = details->GetWidth();
   (*table)(row,1) << rptNewLine << _T("Effective Flange Width = ") << length.SetValue(effFlangeWidth) << rptNewLine;
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IGirder,pGirder);
   MatingSurfaceIndexType nWebs = pGirder->GetMatingSurfaceCount(segmentKey);

   if ( nWebs == 1 )
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
   else
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IIntervals,pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();

   GET_IFACE2(broker,IGirder,pGirder);
   if ( pGirder->IsPrismatic(liveLoadIntervalIdx,segmentKey) )
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Prismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
   else
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Nonprismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Prismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridge,pBridge);
   GET_IFACE2(broker,IPointOfInterest,pPoi);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;
   *pPara << _T("LRFD 4.6.2.6.1") << rptNewLine;
   *pPara << rptNewLine;


   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetExteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   INIT_UV_PROTOTYPE( LengthUnitValue,    xdim,     pDisplayUnits->GetSpanLengthUnit(),      true );
   INIT_UV_PROTOTYPE( LengthUnitValue,    xdim2,    pDisplayUnits->GetComponentDimUnit(),    true );
   INIT_UV_PROTOTYPE( AreaUnitValue,       area,    pDisplayUnits->GetAreaUnit(),            true );

   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_SPAN,&vPoi);
   ATLASSERT(vPoi.size() == 1);
   const pgsPointOfInterest& poi( vPoi.front() );
   Float64 end_size = pBridge->GetSegmentStartEndDistance(segmentKey);

   bool bLeftGirder = pBridge->IsLeftExteriorGirder(segmentKey);

   const auto efw = GetDetails(bridge, gdrID, segmentKey.segmentIndex, poi.GetDistFromStart());
   if (efw.Limits)
   {
      // get details of adjacent girder
      const auto& member = bridge.GetMember(gdrID);
      GirderIDType adjGdrID;
      if (bLeftGirder)
      {
         adjGdrID = member.GetRightID();
      }
      else
      {
         adjGdrID = member.GetLeftID();
      }

      const auto adjacent_efw = GetDetails(bridge, adjGdrID, segmentKey.segmentIndex, poi.GetDistFromStart());

      Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
      Float64 effSpanLength;
      effSpanLength = efw.Limits->GetSpanLength();
      tSlab = efw.Limits->GetSlabDepth();
      const auto& flange = efw.Limits->GetFlanges()[0];
      tWeb = flange.WebThickness;
      wFlange = flange.Width;
      lSpacing = flange.SlabWidth.Left;
      rSpacing = flange.SlabWidth.Right;

      Float64 overhang = (bLeftGirder ? lSpacing : rSpacing);

      (*pPara) << _T("Effective flange width is one half the effective flange width of the adjacent interior beam, plus the least of:") << rptNewLine;
      (*pPara) << _T("One-eighth of the effective span length: ") << _T("(0.125)(") << xdim.SetValue(effSpanLength) << _T(") = "); 
      (*pPara) << xdim.SetValue(0.125*effSpanLength) << _T(" = ") << xdim2.SetValue(0.125*effSpanLength) << rptNewLine;
      (*pPara) << _T("6.0 times the average thickness of the slab, plus the greater of half the web thickness OR one-quarter the width of the top flange of the girder") << rptNewLine;
      (*pPara) << rptTab << _T("(6.0)(") << xdim2.SetValue(tSlab) << _T(") + (0.5)(");
      (*pPara) << xdim2.SetValue(tWeb) << _T(") = ");
      (*pPara) << xdim2.SetValue(6.0*tSlab + 0.5*tWeb) << rptNewLine;
      (*pPara) << rptTab << _T("(6.0)(") << xdim2.SetValue(tSlab) << _T(") + (0.25)(");
      (*pPara) << xdim2.SetValue(wFlange) << _T(") = ");
      (*pPara) << xdim2.SetValue(6.0*tSlab + 0.25*wFlange) << rptNewLine;
      (*pPara) << _T("The width of the overhang: ") << xdim.SetValue(overhang) << _T(" = ") << xdim2.SetValue(overhang) << rptNewLine;
      (*pPara) << rptNewLine;

      effSpanLength = adjacent_efw.Limits->GetSpanLength();
      tSlab = adjacent_efw.Limits->GetSlabDepth();
      const auto& adjacentFlange = adjacent_efw.Limits->GetFlanges()[0];
      tWeb = adjacentFlange.WebThickness;
      wFlange = adjacentFlange.Width;
      lSpacing = adjacentFlange.SlabWidth.Left;
      rSpacing = adjacentFlange.SlabWidth.Right;
      Float64 spacing = rSpacing + lSpacing;

      (*pPara) << _T("The effective flange width for the adjacent interior girder is the least of:") << rptNewLine;
      (*pPara) << _T("One-quarter of the effective span length: ") << _T("(0.25)(") << xdim.SetValue(effSpanLength) << _T(") = "); 
      (*pPara) << xdim.SetValue(0.25*effSpanLength) << _T(" = ") << xdim2.SetValue(0.25*effSpanLength) << rptNewLine;
      (*pPara) << _T("12.0 times the average thickness of the slab, plus the greater of web thickness OR one-half the width of the top flange of the girder") << rptNewLine;
      (*pPara) << rptTab << _T("(12.0)(") << xdim2.SetValue(tSlab) << _T(") + ");
      (*pPara) << xdim2.SetValue(tWeb) << _T(" = ");
      (*pPara) << xdim2.SetValue(12.0*tSlab + tWeb) << rptNewLine;
      (*pPara) << rptTab << _T("(12.0)(") << xdim2.SetValue(tSlab) << _T(") + (0.5)(");
      (*pPara) << xdim2.SetValue(wFlange) << _T(") = ");
      (*pPara) << xdim2.SetValue(12.0*tSlab + 0.5*wFlange) << rptNewLine;
      (*pPara) << _T("The average spacing of adjacent beams: ") << xdim.SetValue(spacing) << _T(" = ") << xdim2.SetValue(spacing) << rptNewLine;

      (*pPara) << rptNewLine << _T("Effective Flange Width = ") << xdim2.SetValue(efw.Width) << rptNewLine;
   }
   else
   {
      GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
      if ( IsSpreadSpacing(pIBridgeDesc->GetGirderSpacingType()) )
      {
         if ( 1 < pBridge->GetGirderCount(poi.GetSegmentKey().groupIndex) )
         {
	         *pPara << _T("Effective flange width is measured at top CL girder and is taken as one-half the distance to the adjacent girder plus the full overhang width") << rptNewLine;
	         if ( bLeftGirder )
            {
	           *pPara << _T("Left Overhang from CL girder = ") << xdim.SetValue(efw.Tributary.Left) << rptNewLine;
            }
	         else
            {
	           *pPara << _T("Left Spacing = ") << xdim.SetValue(efw.Tributary.Left*2) << rptNewLine;
            }
	
	
	
	         if ( bLeftGirder )
            {
	           *pPara << _T("Right Spacing = ") << xdim.SetValue(efw.Tributary.Right*2) << rptNewLine;
            }
	         else
            {
	           *pPara << _T("Right Overhang from CL girder = ") << xdim.SetValue(efw.Tributary.Right) << rptNewLine;
            }
         }
         else
         {
            *pPara << _T("Effective flange width is taken to be the deck overhangs") << rptNewLine;
            *pPara << _T("Left Overhang from CL girder = ") << xdim.SetValue(efw.Tributary.Left) << rptNewLine;
            *pPara << _T("Right Overhang from CL girder = ") << xdim.SetValue(efw.Tributary.Right) << rptNewLine;
         }
      }
      else
      {
         *pPara << _T("Effective flange width is taken as the girder width") << rptNewLine;
      }

      if ( efw.bContinuousBarrier )
      {
         *pPara << _T("Where a structurally continuous concrete barrier is present and is included in the structural analysis as permited in Article 4.5.1 the deck slab overhang width used for the analysis as well as for checking the composite girder resistance may be extended by: ")
            << symbol(DELTA) << _T("w = ") << Sub2(_T("A"),_T("b")) << _T("/(2") << Sub2(_T("t"),_T("s")) << _T(")") << rptNewLine;
         *pPara << Sub2(_T("A"),_T("b")) << _T(" = ") << area.SetValue(efw.Ab) << rptNewLine;
         *pPara << Sub2(_T("t"),_T("s")) << _T(" = ") << xdim2.SetValue(efw.ts) << rptNewLine;
      }

      *pPara << _T("Effective Flange Width = ") << xdim.SetValue(efw.Width) << _T(" = ") << xdim2.SetValue(efw.Width) << rptNewLine;
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Nonprismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridge,pBridge);
   GET_IFACE2(broker,IPointOfInterest,pPoi);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;
   *pPara << _T("LRFD 4.6.2.6.1") << rptNewLine;

   *pPara << rptNewLine;

   bool bLeftGirder = pBridge->IsLeftExteriorGirder(segmentKey);

   GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   bool use_tributary_width = DoUseTributaryWidth( pBridgeDesc);


   if ( use_tributary_width )
   {
       *pPara << _T("Effective flange width is measured at top CL girder and is taken as one-half the distance to the adjacent girder plus the full overhang width") << rptNewLine;
   }
   else
   {
      *pPara << _T("Effective flange width is measured at top CL girder and is one-half the effective width of the adjacent interior beam, plus the least of: ") << rptNewLine;
      *pPara << symbol(DOT) << _T(" One-eights of the effective span length (") << Sub2(_T("w"),_T("1")) << _T(")") << rptNewLine;
      *pPara << symbol(DOT) << _T(" 6 times the average thickness of the slab, plus the greater of one-half the web thickness");
      *pPara << _T(" OR one-quarter the width of the top flange of the girder (") << Sub2(_T("w"),_T("2")) << _T(")") << rptNewLine;
      *pPara << symbol(DOT) << _T(" The width of the overhang (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   }
   *pPara << rptNewLine;


   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetExteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_SPAN, &vPoi);

   Table* table;
   if ( use_tributary_width )
   {
      pgsPointOfInterest poi(vPoi.front());
      Float64 Xs = poi.GetDistFromStart();
      const auto efw = GetDetails(bridge, gdrID, segmentKey.segmentIndex, Xs);

      ColumnIndexType nCol = 5;

      if ( efw.bContinuousBarrier )
      {
          *pPara << _T("Where a structurally continuous concrete barrier is present and is included in the structural analysis as permited in Article 4.5.1 the deck slab overhang width used for the analysis as well as for checking the composite girder resistance may be extended by: ")
                 << symbol(DELTA) << _T("w = ") << Sub2(_T("A"),_T("b")) << _T("/(2") << Sub2(_T("t"),_T("s")) << _T(")") << rptNewLine;

          nCol += 2;
      }

      table = StyleManager::CreateDefaultTable(nCol,_T(""));

      ColumnIndexType col = 0;
      (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),   LengthUnitTag, pDisplayUnits->GetSpanLengthUnit() );
      if (bLeftGirder)
      {
         (*table)(0,col++) << COLHDR(_T("Left Overhang"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
         (*table)(0,col++) << COLHDR(_T("Effective")<<rptNewLine<<_T("Left Overhang"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
      }
      else
      {
         (*table)(0,col++) << COLHDR(_T("Left Spacing"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
      }

      if (bLeftGirder)
      {
         (*table)(0,col++) << COLHDR(_T("Right Spacing"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
      }
      else
      {
         (*table)(0,col++) << COLHDR(_T("Right Overhang"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
         (*table)(0,col++) << COLHDR(_T("Effective")<<rptNewLine<<_T("Right Overhang"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
      }

      if ( efw.bContinuousBarrier )
      {
         (*table)(0,col++) << COLHDR(Sub2(_T("A"),_T("b")),AreaUnitTag,pDisplayUnits->GetAreaUnit() );
         (*table)(0,col++) << COLHDR(Sub2(_T("t"),_T("s")),LengthUnitTag,pDisplayUnits->GetComponentDimUnit() );
      }

      (*table)(0,col++) << COLHDR(_T("Effective")<<rptNewLine<<_T("Flange Width"),LengthUnitTag,pDisplayUnits->GetComponentDimUnit() );
   }
   else
   {
      table = StyleManager::CreateDefaultTable(3,_T(""));

      (*table)(0,0) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),   LengthUnitTag, pDisplayUnits->GetSpanLengthUnit() );
      (*table)(0,1) << _T("Adjacent Interior Beam");
      (*table)(0,2) << _T("This Beam");

      table->SetColumnWidth(1,5.0);
      table->SetColumnWidth(2,5.0);
   }
   *pPara << table;

   INIT_UV_PROTOTYPE( rptPointOfInterest, location,   pDisplayUnits->GetSpanLengthUnit(),   false );
   INIT_UV_PROTOTYPE( LengthUnitValue, spanLength, pDisplayUnits->GetSpanLengthUnit(),   true  );
   INIT_UV_PROTOTYPE( LengthUnitValue, length,     pDisplayUnits->GetComponentDimUnit(), true  );

   INIT_UV_PROTOTYPE( LengthUnitValue, xdim, pDisplayUnits->GetSpanLengthUnit(),   true  );
   INIT_UV_PROTOTYPE( LengthUnitValue, xdim2,     pDisplayUnits->GetComponentDimUnit(), true  );
   INIT_UV_PROTOTYPE( AreaUnitValue, area,     pDisplayUnits->GetAreaUnit(), true  );

   Float64 end_size = pBridge->GetSegmentStartEndDistance(segmentKey);

   RowIndexType row = table->GetNumberOfHeaderRows();
   for ( const pgsPointOfInterest& poi : vPoi)
   {
      ATLASSERT(poi.GetSegmentKey() == segmentKey);

      // using dummy segment index of 0
      Float64 Xs = poi.GetDistFromStart();
      const auto efw = GetDetails(bridge, gdrID, segmentKey.segmentIndex, Xs);

      ColumnIndexType col = 0;
      (*table)(row,col++) << location.SetValue( POI_SPAN, poi );
      if ( !use_tributary_width )
      {
         ATLASSERT(efw.Limits);

         const auto& member = bridge.GetMember(gdrID);
         GirderIDType adjGdrID;
         if (bLeftGirder)
         {
            adjGdrID = member.GetRightID();
         }
         else
         {
            adjGdrID = member.GetLeftID();
         }

         CSegmentKey adjSegmentKey = GetSegmentKey(adjGdrID);

         const auto adjacent_efw = GetDetails(bridge, adjGdrID, adjSegmentKey.segmentIndex, poi.GetDistFromStart());
         ReportEffectiveFlangeWidth_InteriorGirderRow(adjacent_efw.Limits,row,table,pDisplayUnits);
         col++;

         Float64 effSpanLength;
         effSpanLength = efw.Limits->GetSpanLength();
         (*table)(row,col) << Sub2(_T("w"),_T("1")) << _T(" = (0.125)(") << spanLength.SetValue(effSpanLength) << _T(") = ");
         (*table)(row,col) << spanLength.SetValue(0.125*effSpanLength) << _T(" = ") << length.SetValue(0.125*effSpanLength) << rptNewLine;

         FlangeIndexType count;
         count = efw.Limits->GetFlanges().size();

         for ( FlangeIndexType flangeIdx = 0; flangeIdx < count; flangeIdx++ )
         {
            if ( 1 < count )
            {
               (*table)(row,col) << rptNewLine << _T("Top Flange ") << FlangeIndexType(flangeIdx + 1) << rptNewLine;
            }

            Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
            tSlab = efw.Limits->GetSlabDepth();
            const auto& flange = efw.Limits->GetFlanges()[flangeIdx];
            tWeb = flange.WebThickness;
            wFlange = flange.Width;
            lSpacing = flange.SlabWidth.Left;
            rSpacing = flange.SlabWidth.Right;
            (*table)(row,col) << Sub2(_T("w"),_T("2")) << _T(" = (6.0)(") << length.SetValue(tSlab) << _T(") + greater of [ (0.5)(");
            (*table)(row,col) << length.SetValue(tWeb) << _T(") : (0.25)(");
            (*table)(row,col) << length.SetValue(wFlange) << _T(") ] = ");
            (*table)(row,col) << length.SetValue( 6*tSlab + Max(0.5*tWeb,0.25*wFlange) ) << rptNewLine;

            Float64 overhang = (bLeftGirder ? lSpacing : rSpacing);
            (*table)(row,col) << Sub2(_T("w"),_T("3")) << _T(" = ") << spanLength.SetValue(overhang);
            (*table)(row,col) << _T(" = ") << length.SetValue(overhang) << rptNewLine;
         }

         (*table)(row,col) << rptNewLine << _T("Effective Flange Width = ") << length.SetValue(efw.Width) << rptNewLine;
      }
      else
      {
         xdim2.ShowUnitTag(false);
         area.ShowUnitTag(false);


         if ( bLeftGirder )
         {
           (*table)(row,col++) << xdim2.SetValue(efw.DeckOverhang) << rptNewLine;
           (*table)(row,col++) << xdim2.SetValue(efw.Tributary.Left) << rptNewLine;
         }
         else
         {
           (*table)(row,col++) << xdim2.SetValue(efw.Tributary.Left*2) << rptNewLine;
         }

         if ( bLeftGirder )
         {
           (*table)(row,col++) << xdim2.SetValue(efw.Tributary.Right*2) << rptNewLine;
         }
         else
         {
           (*table)(row,col++) << xdim2.SetValue(efw.DeckOverhang) << rptNewLine;
           (*table)(row,col++) << xdim2.SetValue(efw.Tributary.Right) << rptNewLine;
         }

         if ( efw.bContinuousBarrier )
         {
            (*table)(row,col++) << area.SetValue(efw.Ab) << rptNewLine;
            (*table)(row,col++) << xdim2.SetValue(efw.ts) << rptNewLine;
         }

         (*table)(row,col++) << xdim2.SetValue(efw.Width) << rptNewLine;
      }

      row++;
   }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IIntervals,pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();

   GET_IFACE2(broker,IGirder,pGirder);
    if ( pGirder->IsPrismatic(liveLoadIntervalIdx,segmentKey) ) // ??? is this the right gdrID and segIdx to check?
    {
       ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Prismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
    }
    else
    {
       ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Nonprismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
    }
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Prismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   bool use_tributary_width = DoUseTributaryWidth( pBridgeDesc);

   if ( use_tributary_width )
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Prismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
      return;
   }

   GET_IFACE2(broker,IBridge,pBridge);
   GET_IFACE2(broker,IPointOfInterest,pPoi);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;
   *pPara << _T("LRFD 4.6.2.6.1 and  C4.6.2.6.1") << rptNewLine;
   *pPara << _T("For open boxes, the effective flange width of each web should be determined as though each web was an individual supporting element.") << rptNewLine;
   *pPara << rptNewLine;
   *pPara << _T("Effective flange width is the least of: ") << rptNewLine;
   *pPara << symbol(DOT) << _T(" One-quarter of the effective span length (") << Sub2(_T("w"),_T("1")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" 12 times the average thickness of the slab, plus the greater of the web thickness");
   *pPara << _T(" OR one-half the width of the top flange of the girder (") << Sub2(_T("w"),_T("2")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" The average spacing of adjacent webs for interior webs (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" The deck slab overhang plus one-half of the spacing to the adjacent interior web for exterior webs (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   *pPara << rptNewLine;
   
   *pPara << Sub2(_T("w"),_T("2")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("2")) << _T(" for each web") << rptNewLine;
   *pPara << Sub2(_T("w"),_T("3")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("3")) << _T(" for each web") << rptNewLine << rptNewLine;


   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetExteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   INIT_UV_PROTOTYPE( rptPointOfInterest, location,   pDisplayUnits->GetSpanLengthUnit(),   false );
   INIT_UV_PROTOTYPE( LengthUnitValue, spanLength, pDisplayUnits->GetSpanLengthUnit(),   true  );
   INIT_UV_PROTOTYPE( LengthUnitValue, length,     pDisplayUnits->GetComponentDimUnit(), true  );

   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_SPAN, &vPoi);
   ATLASSERT(vPoi.size() == 1);
   const pgsPointOfInterest& poi( vPoi.front() );
   Float64 end_size = pBridge->GetSegmentStartEndDistance(segmentKey);

   bool bLeftGirder = pBridge->IsLeftExteriorGirder(segmentKey);

   const auto* details = &GetLimits(bridge, gdrID, segmentKey.segmentIndex, poi.GetDistFromStart());

   Float64 effSpanLength;
   effSpanLength = details->GetSpanLength();

   FlangeIndexType count;
   count = details->GetFlanges().size();

   for ( FlangeIndexType flangeIdx = 0; flangeIdx < count; flangeIdx++ )
   {
      Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
      tSlab = details->GetSlabDepth();
      const auto& flange = details->GetFlanges()[flangeIdx];
      tWeb = flange.WebThickness;
      wFlange = flange.Width;
      lSpacing = flange.SlabWidth.Left;
      rSpacing = flange.SlabWidth.Right;

      if ( 1 < count )
      {
         (*pPara) << rptNewLine << _T("Top Flange ") << FlangeIndexType(flangeIdx + 1) << rptNewLine;
      }

      (*pPara) << Sub2(_T("w"),_T("2")) << _T(" = (12.0)(") << length.SetValue(tSlab) << _T(") + greater of [ ");
      (*pPara) << length.SetValue(tWeb) << _T(" : (0.5)(");
      (*pPara) << length.SetValue(wFlange) << _T(") ] = ");
      (*pPara) << length.SetValue( 12*tSlab + Max(tWeb,0.5*wFlange) ) << rptNewLine;

      if ( bLeftGirder && flangeIdx == 0 )
      {
         // left exterior web 
         (*pPara) << Sub2(_T("w"),_T("3")) << _T(" = ") << spanLength.SetValue(lSpacing) << _T(" + ");
         (*pPara) << spanLength.SetValue(rSpacing*2) << _T("/2 = ");
         (*pPara) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
         (*pPara) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
      }
      else if ( !bLeftGirder && flangeIdx == count-1 )
      {
         // right exterior web 
         (*pPara) << Sub2(_T("w"),_T("3")) << _T(" = ") << spanLength.SetValue(lSpacing*2) << _T("/2 + ");
         (*pPara) << spanLength.SetValue(rSpacing) << _T(" = ");
         (*pPara) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
         (*pPara) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
      }
      else
      {
         (*pPara) << Sub2(_T("w"),_T("3")) << _T(" = (") << spanLength.SetValue(lSpacing*2) << _T(" + ");
         (*pPara) << spanLength.SetValue(rSpacing*2) << _T(")/2 = ");
         (*pPara) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
         (*pPara) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
      }
   }

   Float64 effFlangeWidth;
   effFlangeWidth = details->GetWidth();
   (*pPara) << rptNewLine << _T("Effective Flange Width = ") << length.SetValue(effFlangeWidth) << rptNewLine;
}

void CFlangeWidthCalculator::ReportEffectiveFlangeWidth_ExteriorGirder_MultiTopFlange_Nonprismatic(const Bridge& bridge,const CSegmentKey& segmentKey,GirderIDType gdrID,Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   bool use_tributary_width = DoUseTributaryWidth( pBridgeDesc);

   if ( use_tributary_width )
   {
      ReportEffectiveFlangeWidth_ExteriorGirder_SingleTopFlange_Nonprismatic(bridge,segmentKey,gdrID,pChapter,pDisplayUnits);
      return;
   }

   GET_IFACE2(broker,IBridge,pBridge);
   GET_IFACE2(broker,IPointOfInterest,pPoi);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;
   *pPara << _T("LRFD 4.6.2.6.1 and  C4.6.2.6.1") << rptNewLine;
   *pPara << _T("For open boxes, the effective flange width of each web should be determined as though each web was an individual supporting element.") << rptNewLine;
   *pPara << rptNewLine;
   *pPara << _T("Effective flange width is the least of: ") << rptNewLine;
   *pPara << symbol(DOT) << _T(" One-quarter of the effective span length (") << Sub2(_T("w"),_T("1")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" 12 times the average thickness of the slab, plus the greater of the web thickness");
   *pPara << _T(" OR one-half the width of the top flange of the girder (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" The average spacing of adjacent webs for interior webs (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   *pPara << symbol(DOT) << _T(" The deck slab overhang plus one-half of the spacing to the adjacent interior web for exterior webs (") << Sub2(_T("w"),_T("3")) << _T(")") << rptNewLine;
   *pPara << rptNewLine;
   
   *pPara << Sub2(_T("w"),_T("2")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("2")) << _T(" for each web") << rptNewLine;
   *pPara << Sub2(_T("w"),_T("3")) << _T(" = ") << symbol(SUM) << Sub2(_T("w"),_T("3")) << _T(" for each web") << rptNewLine << rptNewLine;


   auto factory = GetBeamFactory(segmentKey);
   std::_tstring strImage = factory->GetExteriorGirderEffectiveFlangeWidthImage(broker,pBridge->GetDeckType());

   *pPara << Image(strImagePath + strImage) << rptNewLine;

   Table* table = StyleManager::CreateDefaultTable(2,_T(""));
   *pPara << table;


   (*table)(0,0) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),   LengthUnitTag, pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,1) << _T("");

   table->SetColumnWidth(1,5.0);

   INIT_UV_PROTOTYPE( rptPointOfInterest, location,   pDisplayUnits->GetSpanLengthUnit(),   false );
   INIT_UV_PROTOTYPE( LengthUnitValue, spanLength, pDisplayUnits->GetSpanLengthUnit(),   true  );
   INIT_UV_PROTOTYPE( LengthUnitValue, length,     pDisplayUnits->GetComponentDimUnit(), true  );

   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_SPAN, &vPoi);
   Float64 end_size = pBridge->GetSegmentStartEndDistance(segmentKey);

   bool bLeftGirder = pBridge->IsLeftExteriorGirder(segmentKey);

   RowIndexType row = table->GetNumberOfHeaderRows();
   for ( const pgsPointOfInterest& poi : vPoi)
   {
      const CSegmentKey& segmentKey = poi.GetSegmentKey();
      
      const auto* details = &GetLimits(bridge, gdrID, segmentKey.segmentIndex, poi.GetDistFromStart());

      (*table)(row,0) << location.SetValue( POI_SPAN, poi );

      Float64 effSpanLength;
      effSpanLength = details->GetSpanLength();
      (*table)(row,1) << Sub2(_T("w"),_T("1")) << _T(" = (0.25)(") << spanLength.SetValue(effSpanLength) << _T(") = ");
      (*table)(row,1) << spanLength.SetValue(0.25*effSpanLength) << _T(" = ") << length.SetValue(0.25*effSpanLength) << rptNewLine;

      FlangeIndexType count;
      count = details->GetFlanges().size();

      for ( FlangeIndexType flangeIdx = 0; flangeIdx < count; flangeIdx++ )
      {
         if ( 1 < count )
         {
            (*table)(row,1) << rptNewLine << _T("Web ") << FlangeIndexType(flangeIdx + 1) << rptNewLine;
         }

         Float64 tSlab, tWeb, wFlange, lSpacing, rSpacing;
         tSlab = details->GetSlabDepth();
         const auto& flange = details->GetFlanges()[flangeIdx];
         tWeb = flange.WebThickness;
         wFlange = flange.Width;
         lSpacing = flange.SlabWidth.Left;
         rSpacing = flange.SlabWidth.Right;
         (*table)(row,1) << Sub2(_T("w"),_T("2")) << _T(" = (12.0)(") << length.SetValue(tSlab) << _T(") + greater of [ ");
         (*table)(row,1) << length.SetValue(tWeb) << _T(" : (0.5)(");
         (*table)(row,1) << length.SetValue(wFlange) << _T(") ] = ");
         (*table)(row,1) << length.SetValue( 12*tSlab + Max(tWeb,0.5*wFlange) ) << rptNewLine;

         if ( bLeftGirder && flangeIdx == 0 )
         {
            // left exterior web 
            (*table)(row,1) << Sub2(_T("w"),_T("3")) << _T(" = ") << spanLength.SetValue(lSpacing) << _T(" + ");
            (*table)(row,1) << spanLength.SetValue(rSpacing*2) << _T("/2 = ");
            (*table)(row,1) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
            (*table)(row,1) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
         }
         else if ( !bLeftGirder && flangeIdx == count-1 )
         {
            // right exterior web 
            (*table)(row,1) << Sub2(_T("w"),_T("3")) << _T(" = ") << spanLength.SetValue(lSpacing*2) << _T("/2 + ");
            (*table)(row,1) << spanLength.SetValue(rSpacing) << _T(" = ");
            (*table)(row,1) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
            (*table)(row,1) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
         }
         else
         {
            (*table)(row,1) << Sub2(_T("w"),_T("3")) << _T(" = (") << spanLength.SetValue(lSpacing*2) << _T(" + ");
            (*table)(row,1) << spanLength.SetValue(rSpacing*2) << _T(")/2 = ");
            (*table)(row,1) << spanLength.SetValue(lSpacing+rSpacing); // left and right spacing already halved, but present it as if it isn't
            (*table)(row,1) << _T(" = ") << length.SetValue(lSpacing+rSpacing) << rptNewLine;
         }
      }

      Float64 effFlangeWidth;
      effFlangeWidth = details->GetWidth();
      (*table)(row,1) << rptNewLine << _T("Effective Flange Width = ") << length.SetValue(effFlangeWidth) << rptNewLine;

      row++;
   }
}

std::shared_ptr<PGS::Beams::BeamFactory> CFlangeWidthCalculator::GetBeamFactory(const CSegmentKey& segmentKey) const
{
   auto broker = m_pBroker.lock();
   GET_IFACE2(broker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(segmentKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(segmentKey.girderIndex);
   return pGirder->GetGirderLibraryEntry()->GetBeamFactory();
}

bool CFlangeWidthCalculator::DoUseTributaryWidth(const CBridgeDescription2* pBridgeDesc) const
{
   pgsTypes::SupportedBeamSpacing beamSpacing = pBridgeDesc->GetGirderSpacingType();

   return m_bUseTribWidth || IsAdjacentSpacing(beamSpacing) || WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= WBFL::LRFD::BDSManager::GetEdition();
}

void CFlangeWidthCalculator::SetUseTributaryWidth(bool bUseTribWidth)
{
   m_bUseTribWidth = bUseTribWidth;
}

bool CFlangeWidthCalculator::UseTributaryWidth() const
{
   return m_bUseTribWidth;
}

Float64 CFlangeWidthCalculator::GetEffectiveWidth(const Bridge& bridge, GirderIDType memberID, const Location& location) const
{
   return GetDetails(bridge, memberID, location.Segment, location.Xs).Width;
}

Float64 CFlangeWidthCalculator::GetTributaryWidth(const Bridge& bridge, GirderIDType memberID, const Location& location) const
{
   return GetTributaryWidths(bridge, memberID, location.Segment, location.Xs).GetWidth();
}
