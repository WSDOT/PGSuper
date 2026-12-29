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

#include "StdAfx.h"
#include "EngAgent.h"
#include "AlternativeTensileStressCalculator.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace/PointOfInterest.h>
#include <EAF\EAFUtilities.h>
#include <GeomModel/Line2d.h>
#include <GeomModel/ShapeProperties.h>

/****************************************************************************
CLASS
   pgsAlternativeTensileStressCalculator
****************************************************************************/

////////////////////////// PUBLIC     ///////////////////////////////////////

pgsAlternativeTensileStressCalculator::pgsAlternativeTensileStressCalculator(const CSegmentKey& segmentKey, IntervalIndexType intervalIdx,
                                                                             std::shared_ptr<IBridge> pBridge,std::shared_ptr<IGirder> pGirder,
                                         std::shared_ptr<IShapes> pShapes,std::shared_ptr<ISectionProperties> pSectProps, std::shared_ptr<ILongRebarGeometry> pRebarGeom,
                                         std::shared_ptr<IMaterials> pMaterials,std::shared_ptr<IPointOfInterest> pPoi,bool bLimitBarStress,Float64 fsMax,
                                         bool bGirderStresses) :
m_pBridge(pBridge),
m_pGirder(pGirder),
m_pShapes(pShapes),
m_pSectProps(pSectProps),
m_pRebarGeom(pRebarGeom),
m_pMaterials(pMaterials),
m_pPoi(pPoi)
{
   m_IntervalIdx = intervalIdx;
   m_bLimitBarStress = bLimitBarStress;
   m_fsMax = fsMax;
   m_bGirderStresses = bGirderStresses;
}

void pgsAlternativeTensileStressCalculator::LimitBarStress(bool bLimit)
{
   m_bLimitBarStress = bLimit;
}

bool pgsAlternativeTensileStressCalculator::LimitBarStress() const
{
   return m_bLimitBarStress;
}

void pgsAlternativeTensileStressCalculator::SetBarStressLimit(Float64 fsMax)
{
   m_fsMax = fsMax;
}

Float64 pgsAlternativeTensileStressCalculator::GetBarStressLimit() const
{
   return m_fsMax;
}

Float64 pgsAlternativeTensileStressCalculator::ComputeAlternativeStressRequirements(
                                        const pgsPointOfInterest& poi, const GDRCONFIG* pConfig,
                                        Float64 fTop, Float64 fBot, 
                                        Float64 fLimitWithoutRebar, Float64 fLimitWithRebar,
                                        Float64 *pYna, Float64 *pAreaTens, Float64 *pT, 
                                        Float64 *pAsProvd, Float64 *pAsReqd, bool* pIsAdequateRebar)
{
   // Determine neutral axis location and mild steel requirement for alternative tensile stress
   typedef enum {slAllTens, slAllComp, slTopTens, slBotTens} StressLocation;
   StressLocation stressLoc;
   Float64 Yna = -1;

   Float64 H;
   if ( m_bGirderStresses )
   {
      H = m_pGirder->GetHeight(poi);
   }
   else
   {
      H = m_pBridge->GetStructuralSlabDepth(poi);
   }

   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   // Determine bar stress
   Float64 Es, fy, fu;
   if ( m_bGirderStresses )
   {
      CClosureKey closureKey;
      if ( m_pPoi->IsInClosureJoint(poi,&closureKey) )
      {
         m_pMaterials->GetClosureJointLongitudinalRebarProperties(closureKey,&Es,&fy,&fu);
      }
      else
      {
         m_pMaterials->GetSegmentLongitudinalRebarProperties(segmentKey,&Es,&fy,&fu);
      }
   }
   else
   {
      m_pMaterials->GetDeckRebarProperties(&Es,&fy,&fu);
   }

   // Max bar stress for computing higher allowable temporary tensile [lrfd 5.9.2.3.1b (pre2017: 5.9.4.1.2)]
   Float64 allowable_bar_stress = 0.5*fy;
   if ( m_bLimitBarStress && m_fsMax < allowable_bar_stress )
   {
       allowable_bar_stress = m_fsMax;
   }

   if ( ::IsLE(fTop,0.0) && ::IsLE(fBot,0.0) )
   {
      // compression over entire cross section
      stressLoc = slAllComp;
   }
   else if ( 0.0 < fTop && 0.0 < fBot )
   {
       // tension over entire cross section
      stressLoc = slAllTens;
   }
   else
   {
      ATLASSERT( BinarySign(fBot) != BinarySign(fTop) );

      stressLoc = 0.0 < fBot ? slBotTens : slTopTens;

      // Location of neutral axis from Bottom of Girder/Deck
      Yna = (IsZero(fBot) ? 0 : H - (fTop*H/(fTop-fBot)) );

      ATLASSERT( 0 <= Yna );
   }

   // Compute area on concrete in tension and total tension
   Float64 AreaTens; // area of concrete in tension
   Float64 T;        // tension
   if ( stressLoc == slAllComp )
   {
       // Compression over entire cross section
      AreaTens = 0.0;
      T = 0.0;
   }
   else if ( stressLoc == slAllTens )
   {
       // Tension over entire cross section
      if ( m_bGirderStresses )
      {
         AreaTens = m_pSectProps->GetAg(m_IntervalIdx,poi);
      }
      else
      {
         AreaTens = m_pSectProps->GetTributaryDeckArea(poi);
      }

       Float64 fAvg = (fTop + fBot)/2;
       T = fAvg * AreaTens;

       ATLASSERT( T != 0 );
   }
   else
   {
      if (m_bGirderStresses )
      {
         // Clip shape to determine concrete tension area
         using WBFL::Geometry::Line2d;
         const auto shape = m_pShapes->CreateSegmentShape(m_IntervalIdx, poi, pgsTypes::scGirder);
         PRECONDITION_NOT_NULL(shape);
         const Float64 Y = shape->GetLocatorPoint(WBFL::Geometry::Shape::LocatorPoint::BottomCenter).Y() + Yna;
         const WBFL::Geometry::Point2d left(-10000, Y);
         const WBFL::Geometry::Point2d right(10000, Y);
         std::unique_ptr<WBFL::Geometry::Shape> clipped_shape; // the part on the right side of the clipping line

         Float64 fAvg;

         if ( stressLoc == slTopTens )
         {
             // Tension top, compression bottom
             // line needs to go right to left
            clipped_shape = shape->CreateClippedShape(Line2d(right, left), Line2d::Side::Left);

            fAvg = fTop / 2;
         }
         else
         {
            // Compression Top, Tension Bottom
            // line needs to go left to right
            ATLASSERT(stressLoc==slBotTens);
            clipped_shape = shape->CreateClippedShape(Line2d(left, right), Line2d::Side::Left);

            fAvg = fBot / 2;
         }

         AreaTens = clipped_shape ? clipped_shape->GetProperties().GetArea() : 0.0;

         T = fAvg * AreaTens;
      }
      else
      {
         Float64 fAvg;
         Float64 Weff = m_pSectProps->GetTributaryFlangeWidth(poi);
         if ( stressLoc == slTopTens )
         {
            AreaTens = (H-Yna)*Weff;
            fAvg = fTop/2;
         }
         else
         {
            AreaTens = Yna*Weff;
            fAvg = fBot/2;
         }

         T = fAvg * AreaTens;
      }


      ATLASSERT( T != 0 );
   }

   // Area of steel required to meet higher tensile stress requirement
   Float64 AsReqd = T/allowable_bar_stress;
   ATLASSERT( 0 <= AsReqd );

   // NOTE: This function assumes that longitudinal rebar does not change during design.
   // This will need to be revisited if we start designing longitudinal rebar.

   // Compute area of rebar actually provided in tension zone. Reduce values for development
   Float64 AsProvd = 0.0; // As provided
   if ( stressLoc != slAllComp )
   {
      if (m_bGirderStresses )
      {
         pgsTypes::ConcreteType conc_type;
         Float64 fci, fct;
         bool isfct;
         if ( pConfig == nullptr )
         {
            CClosureKey closureKey;
            if ( m_pPoi->IsInClosureJoint(poi,&closureKey) )
            {
               fci       = m_pMaterials->GetClosureJointDesignFc(closureKey,m_IntervalIdx);
               conc_type = m_pMaterials->GetClosureJointConcreteType(closureKey);
               isfct     = m_pMaterials->DoesClosureJointConcreteHaveAggSplittingStrength(closureKey);
               fct       = isfct ? m_pMaterials->GetClosureJointConcreteAggSplittingStrength(closureKey) : 0.0;
            }
            else
            {
               fci       = m_pMaterials->GetSegmentDesignFc(segmentKey,m_IntervalIdx);
               conc_type = m_pMaterials->GetSegmentConcreteType(segmentKey);
               isfct     = m_pMaterials->DoesSegmentConcreteHaveAggSplittingStrength(segmentKey);
               fct       = isfct ? m_pMaterials->GetSegmentConcreteAggSplittingStrength(segmentKey) : 0.0;
            }
         }
         else
         {
            fci       = pConfig->fci;
            conc_type = pConfig->ConcType;
            isfct     = pConfig->bHasFct;
            fct       = pConfig->Fct;
         }

         for (const auto& bar : m_pRebarGeom->GetRebars(poi))
         {
            Float64 as = bar.Rebar->GetNominalArea();

            // Adjust bar area for development
            Float64 dev_length_factor = m_pRebarGeom->GetDevLengthFactor(poi, bar, conc_type, fci, isfct, fct);

            as *= dev_length_factor;

            if (stressLoc == slAllTens)
            {
               // all bars in tension - just add
               AsProvd += as;
            }
            else
            {
               const Float64 y = bar.Location.Y() + H; // from the bottom of the girder

               // Add bar if it's on right side of NA
               if ( stressLoc == slTopTens && Yna < y)
               {
                  AsProvd += as;
               }
               else if ( stressLoc == slBotTens && y < Yna)
               {
                  AsProvd += as;
               }
            }

         }
      }
      else
      {
         // deck stresses
#pragma Reminder("UPDATE: need to account for development length")
         if ( stressLoc == slAllTens )
         {
            AsProvd += m_pRebarGeom->GetAsTopMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
            AsProvd += m_pRebarGeom->GetAsBottomMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
         }
         else if ( stressLoc == slTopTens )
         {
            if ( Yna <= m_pRebarGeom->GetTopMatLocation(poi,pgsTypes::drbAll,pgsTypes::drcAll) )
            {
               AsProvd += m_pRebarGeom->GetAsTopMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
            }

            if ( Yna <= m_pRebarGeom->GetBottomMatLocation(poi,pgsTypes::drbAll,pgsTypes::drcAll) )
            {
               AsProvd += m_pRebarGeom->GetAsBottomMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
            }
         }
         else if ( stressLoc == slBotTens )
         {
            if ( m_pRebarGeom->GetTopMatLocation(poi,pgsTypes::drbAll,pgsTypes::drcAll) <= Yna )
            {
               AsProvd += m_pRebarGeom->GetAsTopMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
            }

            if ( m_pRebarGeom->GetBottomMatLocation(poi,pgsTypes::drbAll,pgsTypes::drcAll) <= Yna )
            {
               AsProvd += m_pRebarGeom->GetAsBottomMat(poi,pgsTypes::drbAll,pgsTypes::drcAll);
            }
         }
      }
   }

   // Now we can determine which allowable we can use
   Float64 fLimit;
   if (AsReqd <= AsProvd)
   {
      // if the section is in compression, use the without rebar allowable... sometimes there are segments without
      // mild reinforcement, in all compression, and the allowable is reported for the with rebar case. This causes
      // confusion... for the all compression case, the tension allowable doesn't matter anyway
      fLimit = (stressLoc == slAllComp ? fLimitWithoutRebar : fLimitWithRebar);
      *pIsAdequateRebar = true;
   }
   else
   {
      fLimit = fLimitWithoutRebar;
      *pIsAdequateRebar = false;
   }

   *pYna      = Yna;
   *pAreaTens = AreaTens;
   *pT        = T;
   *pAsProvd  = AsProvd;
   *pAsReqd   = AsReqd;

   return fLimit;
}

void pgsAlternativeTensileStressCalculator::ComputeReqdFcTens(const CSegmentKey& segmentKey,Float64 ft, // stress demand
                       Float64 rcsT, bool rcsBfmax, Float64 rcsFmax, Float64 rcsTalt, // allowable stress coeff's
                       Float64* pFcNo,Float64* pFcWithRebar)
{
   if ( 0 < ft )
   {
      auto broker = EAFGetBroker();
      GET_IFACE2(broker,IMaterials,pMaterials);
      Float64 lambda = pMaterials->GetSegmentLambda(segmentKey);

      // Without rebar
      if ( rcsBfmax && (rcsFmax < ft) )
      {
         // allowable stress is limited and we hit the limit
         *pFcNo = NO_AVAILABLE_CONCRETE_STRENGTH;
      }
      else
      {
         *pFcNo = pow(ft/(lambda*rcsT),2);
      }

      // With rebar
      *pFcWithRebar = pow(ft/(lambda*rcsTalt),2);

   }
   else
   {
      // Compression
      *pFcNo = 0.0;
      *pFcWithRebar = 0.0;
   }
}
