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

#include "stdafx.h"
#include "Beams.h"
#include <Beams\Helper.h>
#include <IFace\Bridge.h>

#include <PsgLib\BridgeDescription2.h>
#include <PgsExt/PoiMgr.h>


using namespace WBFL::Reporter;

using namespace PGS::Beams;

void PGS::Beams::ReportLeverRule(Paragraph* pPara,bool isMoment, Float64 specialFactor, WBFL::LRFD::ILiveLoadDistributionFactor::LeverRuleMethod& lrd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits)
{
   if (lrd.Nb>1)
   {
      INIT_UV_PROTOTYPE( LengthUnitValue,    xdim,    pDisplayUnits->GetSpanLengthUnit(),    true );
      INIT_SCALAR_PROTOTYPE(Scalar, scalar, pDisplayUnits->GetScalarFormat());

      std::vector<Float64>::iterator iter;
      std::_tstring strImageName(lrd.bWasExterior ? _T("LeverRuleExterior.gif") : _T("LeverRuleInterior.gif"));
      (*pPara) << Image(std::_tstring(std::_tstring(StyleManager::GetImagePath())) + strImageName) << rptNewLine;
      (*pPara) << _T("Multiple Presence Factor: m = ") << lrd.m << rptNewLine;
      (*pPara) << _T("    Number of Lanes used to compute Multiple Presence Factor = ") << lrd.nLanesUsed << rptNewLine;
      if (isMoment)
      {
         (*pPara) << _T("mg") << Super((lrd.bWasExterior ? _T("ME") : _T("MI"))) << Sub((lrd.nLanesUsed > 1 ? _T("2+") : _T("1"))) << _T(" = (");
      }
      else
      {
         (*pPara) << _T("mg") << Super((lrd.bWasExterior ? _T("VE") : _T("VI"))) << Sub((lrd.nLanesUsed > 1 ? _T("2+") : _T("1"))) << _T(" = (");
      }

      if (specialFactor != 1.0)
      {
         (*pPara) << lrd.m << _T(")(")<<specialFactor<<_T(")[");
      }
      else
      {
         (*pPara) << lrd.m << _T(")[");
      }

      Float64 Sleft = lrd.Sleft;
      Float64 Sright = lrd.Sright;

      if (IsEqual(Sleft,Sright))
      {
         // equal spacing, take absolute values
         for ( iter = lrd.AxleLocations.begin(); iter != lrd.AxleLocations.end(); iter++ )
         {
            Float64 d = fabs(*iter);

            if ( iter != lrd.AxleLocations.begin() )
               (*pPara) << _T(" + ");

            (*pPara) << _T("(") << xdim.SetValue(d) << _T(")") << _T("(P/2)");
         }
         (*pPara) << _T("]/[(") << xdim.SetValue(Sleft) << _T(")(P)]");
      }
      else
      {
         // Unequal spacing, see if we have left and/or right
         bool is_left=false;
         bool is_right=false;
         for ( iter = lrd.AxleLocations.begin(); iter != lrd.AxleLocations.end(); iter++ )
         {
            Float64 d = (*iter);
            if (d < 0.0)
            {
               is_left=true;
            }
            else
            {
               is_right=true;
            }
         }

         if (is_left && is_right)
            (*pPara) << _T(" [");

         // do left, then right
         if (is_left)
         {
            bool first=true;
            for ( iter = lrd.AxleLocations.begin(); iter != lrd.AxleLocations.end(); iter++ )
            {
               Float64 d = (*iter);
               if (d < 0.0)
               {
                  if ( !first )
                     (*pPara) << _T(" + ");

                  d*=-1;

                  (*pPara) << _T("(") << xdim.SetValue(d) << _T(")") << _T("(P/2)");
                  first = false;
               }
            }
            (*pPara) << _T("]/[(") << xdim.SetValue(Sleft) << _T(")(P)]");
         }

         // right
         if (is_left && is_right)
            (*pPara) << _T(" + [");

         if (is_right)
         {
            bool first=true;
            for ( iter = lrd.AxleLocations.begin(); iter != lrd.AxleLocations.end(); iter++ )
            {
               Float64 d = (*iter);
               if (d > 0.0)
               {
                  if ( !first )
                     (*pPara) << _T(" + ");


                  (*pPara) << _T("(") << xdim.SetValue(d) << _T(")") << _T("(P/2)");
                  first = false;
               }
            }
            (*pPara) << _T("]/[(") << xdim.SetValue(Sright) << _T(")(P)]");
         }

         if (is_left && is_right)
            (*pPara) << _T(" ]");
      }

      (*pPara) << _T(" = ") << scalar.SetValue(lrd.mg) << rptNewLine;
   }
   else
   {
      ATLASSERT(lrd.Nb==1);
      (*pPara) << _T("For a single-beam superstructure, the lever rule decomposes to the Lanes/Beams method") << rptNewLine;
      WBFL::LRFD::ILiveLoadDistributionFactor::LanesBeamsMethod lbm;
      lbm.mg = lrd.mg;
      lbm.Nl = lrd.nLanesUsed;
      lbm.Nb = 1;
      lbm.m  = lrd.m;

      PGS::Beams::ReportLanesBeamsMethod(pPara,lbm,pBroker,pDisplayUnits);
   }
}

void PGS::Beams::ReportRigidMethod(Paragraph* pPara,WBFL::LRFD::ILiveLoadDistributionFactor::RigidMethod& rd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits)
{
   INIT_UV_PROTOTYPE( LengthUnitValue,    xdim,    pDisplayUnits->GetSpanLengthUnit(),    true );

   INIT_SCALAR_PROTOTYPE(Scalar, scalar, pDisplayUnits->GetScalarFormat());

   (*pPara) << Image(std::_tstring(std::_tstring(StyleManager::GetImagePath())) + _T("RigidMethod.gif")) << rptNewLine;
   (*pPara) << _T("Multiple Presence Factor: m = ") << rd.m << rptNewLine;
   (*pPara) << _T("g = ") << _T("(") << rd.Nl << _T("/") << rd.Nb << _T(") + (") << xdim.SetValue(rd.Xext) << _T(")[");
   std::vector<Float64>::iterator iter;
   for ( iter = rd.e.begin(); iter != rd.e.end(); iter++ )
   {
      Float64 e = *iter;
      if ( iter != rd.e.begin() )
         (*pPara) << _T(" + ");

      (*pPara) << _T("(") << xdim.SetValue(e) << _T(")");

   }
   (*pPara) << _T("]/[");
   for ( iter = rd.x.begin(); iter != rd.x.end(); iter++ )
   {
      Float64 x = *iter;
      if ( iter != rd.x.begin() )
         (*pPara) << _T(" + ");

      (*pPara) << _T("(") << xdim.SetValue(x) << _T(")") << Super(_T("2"));
   }
   (*pPara) << _T("] = ") << scalar.SetValue(rd.mg/rd.m) << rptNewLine;
   (*pPara) << _T("mg") << Super(_T("ME")) << Sub((rd.e.size() > 1 ? _T("2+") : _T("1"))) << _T(" = ") << scalar.SetValue(rd.mg) << rptNewLine;
}

void PGS::Beams::ReportLanesBeamsMethod(Paragraph* pPara,WBFL::LRFD::ILiveLoadDistributionFactor::LanesBeamsMethod& rd,std::shared_ptr<WBFL::EAF::Broker> pBroker,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits)
{
   INIT_SCALAR_PROTOTYPE(Scalar, scalar, pDisplayUnits->GetScalarFormat());

   (*pPara) << _T("Multiple Presence Factor: m = ") << rd.m << rptNewLine;
   (*pPara) << _T("g = ") << _T("(") << rd.m <<_T(")(")<< rd.Nl << _T("/") << rd.Nb << _T(") = ") << scalar.SetValue(rd.mg) << rptNewLine;
}


bool PGS::Beams::IsInEndBlock(Float64 Xs, pgsTypes::SectionBias sectionBias, Float64 leftEndBlockLength, Float64 rightEndBlockLength, Float64 Lg)
{
   if (
      (0.0 < leftEndBlockLength && (sectionBias == pgsTypes::sbLeft ? IsLE(Xs, leftEndBlockLength) : IsLT(Xs, leftEndBlockLength))) ||
      (0.0 < rightEndBlockLength && (sectionBias == pgsTypes::sbLeft ? IsLT(Lg - Xs, rightEndBlockLength) : IsLE(Lg - Xs, rightEndBlockLength)))
      )
   {
      return true;
   }
   else
   {
      return false;
   }
}

bool PGS::Beams::IsInEndBlock(Float64 Xs, pgsTypes::SectionBias sectionBias, Float64 endBlockLength, Float64 Lg)
{
   return PGS::Beams::IsInEndBlock(Xs, sectionBias, endBlockLength, endBlockLength, Lg);
}

bool PGS::Beams::IsSupportedDeckType(pgsTypes::SupportedDeckType deckType, const BeamFactory* pFactory, pgsTypes::SupportedBeamSpacing spacingType)
{
   pgsTypes::SupportedDeckTypes deckTypes = pFactory->GetSupportedDeckTypes(spacingType);
   auto found = std::find(deckTypes.cbegin(), deckTypes.cend(), deckType);
   return found == deckTypes.end() ? false : true;
}

void PGS::Beams::LayoutIBeamEndBlockPointsOfInterest(const CSegmentKey& segmentKey,const CPrecastSegmentData* pSegment, Float64 segmentLength,pgsPoiMgr* pPoiMgr)
{
   if (0 < (pSegment->EndBlockLength[pgsTypes::metStart] + pSegment->EndBlockTransitionLength[pgsTypes::metStart]))
   {
      // start of end block transition (wide end, tapering down to width of web)
      if (IsZero(pSegment->EndBlockTransitionLength[pgsTypes::metStart]))
      {
         // there is an abrupt section change
         pgsPointOfInterest poiStartEndBlock1(segmentKey, pSegment->EndBlockLength[pgsTypes::metStart], POI_SECTCHANGE_LEFTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiStartEndBlock1) != INVALID_ID);

         pgsPointOfInterest poiStartEndBlock2(segmentKey, pSegment->EndBlockLength[pgsTypes::metStart], POI_SECTCHANGE_RIGHTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiStartEndBlock2) != INVALID_ID);
      }
      else
      {
         // there is a smooth taper over the transition length
         pgsPointOfInterest poiStartEndBlock1(segmentKey, pSegment->EndBlockLength[pgsTypes::metStart], POI_SECTCHANGE_TRANSITION);
         VERIFY(pPoiMgr->AddPointOfInterest(poiStartEndBlock1) != INVALID_ID);

         // end of end block transition (end block is the width of the web)
         pgsPointOfInterest poiStartEndBlock2(segmentKey, pSegment->EndBlockLength[pgsTypes::metStart] + pSegment->EndBlockTransitionLength[pgsTypes::metStart], POI_SECTCHANGE_TRANSITION);
         VERIFY(pPoiMgr->AddPointOfInterest(poiStartEndBlock2) != INVALID_ID);
      }
   }

   if (0 < (pSegment->EndBlockLength[pgsTypes::metEnd] + pSegment->EndBlockTransitionLength[pgsTypes::metEnd]))
   {
      if (IsZero(pSegment->EndBlockTransitionLength[pgsTypes::metEnd]))
      {
         // there is an abrupt section change
         pgsPointOfInterest poiEndEndBlock2(segmentKey, segmentLength - pSegment->EndBlockLength[pgsTypes::metEnd] - pSegment->EndBlockTransitionLength[pgsTypes::metEnd], POI_SECTCHANGE_LEFTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiEndEndBlock2) != INVALID_ID);

         pgsPointOfInterest poiEndEndBlock1(segmentKey, segmentLength - pSegment->EndBlockLength[pgsTypes::metEnd] - pSegment->EndBlockTransitionLength[pgsTypes::metEnd], POI_SECTCHANGE_RIGHTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiEndEndBlock1) != INVALID_ID);
      }
      else
      {
         // there is a smooth taper over the transition length

         // end of end block transition (end block is the width of the web)
         pgsPointOfInterest poiEndEndBlock2(segmentKey, segmentLength - pSegment->EndBlockLength[pgsTypes::metEnd] - pSegment->EndBlockTransitionLength[pgsTypes::metEnd], POI_SECTCHANGE_TRANSITION);
         VERIFY(pPoiMgr->AddPointOfInterest(poiEndEndBlock2) != INVALID_ID);

         // start of end block transition (wide end)
         pgsPointOfInterest poiEndEndBlock1(segmentKey, segmentLength - pSegment->EndBlockLength[pgsTypes::metEnd], POI_SECTCHANGE_TRANSITION);
         VERIFY(pPoiMgr->AddPointOfInterest(poiEndEndBlock1) != INVALID_ID);
      }
   }
}

Float64 BEAMSFUNC PGS::Beams::GetWebThickeningPierLocation(std::shared_ptr<IBridge> pBridge, const CSegmentKey& segmentKey, Float64 segmentLength)
{
   Float64 Xpier = -1.0;
   PierIndexType nPiers = pBridge->GetPierCount();
   for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
   {
      if (pBridge->IsInteriorPier(pierIdx))
      {
         const auto Xs = pBridge->GetPierLocationInSegment(pierIdx, segmentKey);
         if (Xs && 0.0 < *Xs && *Xs < segmentLength)
         {
            Xpier = *Xs;
            break;
         }
      }
   }

   return Xpier;
}

void PGS::Beams::LayoutWebThickeningPointsOfInterest(std::shared_ptr<IBridge> pBridge, const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, Float64 segmentLength, pgsPoiMgr* pPoiMgr)
{
   Float64 Xpier = GetWebThickeningPierLocation(pBridge, segmentKey, segmentLength);

   if (IsZero(pSegment->WebThickeningWidth) || IsZero(pSegment->WebThickeningLength) || Xpier < 0.0)
      return;

   Float64 L  = pSegment->WebThickeningLength;
   Float64 Lt = pSegment->WebThickeningTransitionLength;

   // Boundaries of full-width zone
   Float64 xs1 = Xpier - L;
   Float64 xs2 = Xpier + L;
   // Boundaries of taper zones
   Float64 xt1 = Xpier - (L + Lt);
   Float64 xt2 = Xpier + (L + Lt);

   // shorthand lambda's for adding transition POIs and step POIs.
   auto addTransitionPoi = [&](Float64 Xs)
   {
      if (0.0 <= Xs && Xs <= segmentLength)
      {
         pgsPointOfInterest poi(segmentKey, Xs, POI_SECTCHANGE_TRANSITION);
         VERIFY(pPoiMgr->AddPointOfInterest(poi) != INVALID_ID);
      }
   };

   auto addStepChangePoi = [&](Float64 Xs)
   {
      if (0.0 <= Xs && Xs <= segmentLength)
      {
         pgsPointOfInterest poiL(segmentKey, Xs, POI_SECTCHANGE_LEFTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiL) != INVALID_ID);
         pgsPointOfInterest poiR(segmentKey, Xs, POI_SECTCHANGE_RIGHTFACE);
         VERIFY(pPoiMgr->AddPointOfInterest(poiR) != INVALID_ID);
      }
   };

   // Add the pois
   if (!IsZero(Lt))
   {
      addTransitionPoi(xt1);
      addTransitionPoi(xt2);

      addTransitionPoi(xs1);
      addTransitionPoi(xs2);
   }
   else
   {  
      addStepChangePoi(xs1);
      addStepChangePoi(xs2);
   }
}
