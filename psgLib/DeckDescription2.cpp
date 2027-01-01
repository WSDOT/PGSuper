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
#include <System/CheckedRead.h>
#include <System/InputRules.h>
#include <PsgLib\DeckDescription2.h>
#include <PsgLib\BridgeDescription2.h>
#include <Units\Convert.h>
#include <StdIo.h>

#include <IFace\Tools.h>
#include <IFace\Project.h>

#include <WbflAtlExt.h>

/****************************************************************************
CLASS
   CDeckDescription2
****************************************************************************/


CDeckDescription2::CDeckDescription2() :
   OverhangTaper{ pgsTypes::dotTopTopFlange,pgsTypes::dotTopTopFlange },
   OverhangEdgeDepth{ WBFL::Units::ConvertToSysUnits(7.0, WBFL::Units::Measure::Inch),WBFL::Units::ConvertToSysUnits(7.0, WBFL::Units::Measure::Inch) }
{
   DeckType               = pgsTypes::sdtCompositeCIP;
   TransverseConnectivity = pgsTypes::atcConnectedAsUnit; // only applicable if girder spacing is adjacent

   GrossDepth       = WBFL::Units::ConvertToSysUnits(  8.5, WBFL::Units::Measure::Inch );
   HaunchShape      = pgsTypes::hsFilleted; // default until version 2

   Concrete.Type             = pgsTypes::Normal;
   Concrete.bHasInitial      = false;
   Concrete.Fci              = 0; // not using
   Concrete.Eci              = 0; // not using
   Concrete.bUserEci         = false; // not using
   Concrete.Fc               = WBFL::Units::ConvertToSysUnits(4.,WBFL::Units::Measure::KSI);
   Concrete.StrengthDensity  = WBFL::Units::ConvertToSysUnits(160.,WBFL::Units::Measure::LbfPerFeet3);
   Concrete.WeightDensity    = WBFL::Units::ConvertToSysUnits(160.,WBFL::Units::Measure::LbfPerFeet3);
   Concrete.MaxAggregateSize = WBFL::Units::ConvertToSysUnits(0.75,WBFL::Units::Measure::Inch);
   Concrete.EcK1             = 1.0;
   Concrete.EcK2             = 1.0;
   Concrete.CreepK1          = 1.0;
   Concrete.CreepK2          = 1.0;
   Concrete.ShrinkageK1      = 1.0;
   Concrete.ShrinkageK2      = 1.0;
   Concrete.bUserEc          = false;
   Concrete.Ec               = WBFL::Units::ConvertToSysUnits(4200.,WBFL::Units::Measure::KSI);
   Concrete.bHasFct          = false;
   Concrete.Fct              = 0.0;

   Concrete.bACIUserParameters = false;
   Concrete.A                  = WBFL::Units::ConvertToSysUnits(4.0,WBFL::Units::Measure::Day);
   Concrete.B                  = 0.85;
   Concrete.CureMethod         = pgsTypes::Moist;
   Concrete.ACI209CementType   = pgsTypes::TypeI;

   Concrete.CEBFIPCementType   = pgsTypes::N;

   WearingSurface = pgsTypes::wstSacrificialDepth;
   bInputAsDepthAndDensity = false;
   OverlayWeight  = WBFL::Units::ConvertToSysUnits( 25.0, WBFL::Units::Measure::PSF );
   OverlayDensity = 0;
   OverlayDepth = 0;
   SacrificialDepth = WBFL::Units::ConvertToSysUnits(  0.5, WBFL::Units::Measure::Inch );
   PanelDepth       = WBFL::Units::ConvertToSysUnits(  0.0, WBFL::Units::Measure::Inch );
   PanelSupport     = WBFL::Units::ConvertToSysUnits(  4.0, WBFL::Units::Measure::Inch );
                         // for horizontal shear capacity)

   Condition = pgsTypes::cfGood;
   ConditionFactor = 1.0;

   m_pBridgeDesc = nullptr;
}

CDeckDescription2::CDeckDescription2(const CDeckDescription2& rOther)
{
   MakeCopy(rOther,true/*copy data only*/);
}

CDeckDescription2::~CDeckDescription2()
{
}

CDeckDescription2& CDeckDescription2::operator= (const CDeckDescription2& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

void CDeckDescription2::CopyDeckData(const CDeckDescription2* pDeck)
{
   MakeCopy(*pDeck,true/*copy data only*/);
}

bool CDeckDescription2::operator == (const CDeckDescription2& rOther) const
{
   if ( DeckType != rOther.DeckType )
   {
      return false;
   }

   if ( TransverseConnectivity != rOther.TransverseConnectivity )
   {
      return false;
   }

   if ( !IsEqual( GrossDepth, rOther.GrossDepth ) )
   {
      return false;
   }

   if ( OverhangTaper[pgsTypes::stLeft] != rOther.OverhangTaper[pgsTypes::stLeft] || OverhangTaper[pgsTypes::stRight] != rOther.OverhangTaper[pgsTypes::stRight])
   {
      return false;
   }

   if ( !IsEqual( OverhangEdgeDepth[pgsTypes::stLeft], rOther.OverhangEdgeDepth[pgsTypes::stLeft]) || !IsEqual(OverhangEdgeDepth[pgsTypes::stRight], rOther.OverhangEdgeDepth[pgsTypes::stRight]))
   {
      return false;
   }

   if ( HaunchShape != rOther.HaunchShape )
   {
      return false;
   }

   if ( Concrete != rOther.Concrete )
   {
      return false;
   }

   if (bInputAsDepthAndDensity != rOther.bInputAsDepthAndDensity)
      return false;

   if (bInputAsDepthAndDensity)
   {
      if (!IsEqual(OverlayDepth, rOther.OverlayDepth))
      {
         return false;
      }

      if (!IsEqual(OverlayDensity, rOther.OverlayDensity))
      {
         return false;
      }
   }
   else
   {
      if (!IsEqual(OverlayWeight, rOther.OverlayWeight))
      {
         return false;
      }
   }

	if ( !IsEqual( SacrificialDepth, rOther.SacrificialDepth ) )
   {
      return false;
   }

   if ( PanelDepth != rOther.PanelDepth )
   {
      return false;
   }

   if ( PanelSupport != rOther.PanelSupport )
   {
      return false;
   }

   if ( DeckRebarData != rOther.DeckRebarData )
   {
      return false;
   }

   if ( WearingSurface != rOther.WearingSurface )
   {
      return false;
   }

   if ( DeckEdgePoints != rOther.DeckEdgePoints )
   {
      return false;
   }

   if ( Condition != rOther.Condition )
   {
      return false;
   }

   if ( !IsEqual(ConditionFactor,rOther.ConditionFactor) )
   {
      return false;
   }

   return true;
}

bool CDeckDescription2::operator != (const CDeckDescription2& rOther) const
{
   return !operator==( rOther );
}

// this global and free function are used to clean up neg moment rebar data
// during load. See information at bottom of Load method
PierIndexType g_NumPiers2;
bool MaxPierIdx2(CDeckRebarData::NegMomentRebarData& rebarData)
{
   return g_NumPiers2 <= rebarData.PierIdx;
}

void CDeckDescription2::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;

   // Values that this deck doesn't use aren't checked. They are kept in case the user goes back to a deck that uses them.
   const bool isDeck = DeckType != pgsTypes::sdtNone;
   const bool hasPanels = DeckType == pgsTypes::sdtCompositeSIP;
   if (isDeck)
   {
      RequirePositive(report, GrossDepth, _T("PGS.Deck.Depth"), _T("The depth of the deck"));
      if (hasPanels)
      {
         RequirePositive(report, PanelDepth, _T("PGS.Deck.PanelDepth"), _T("The depth of the deck panels"));
         RequireZeroOrMore(report, PanelSupport, _T("PGS.Deck.PanelSupport"), _T("The support width of the deck panels"));
      }

      auto concrete = Concrete;
      concrete.bHasInitial = false; // a deck has no initial strength, but older files have a value for it
      concrete.Validate(false, report);
      DeckRebarData.Validate(report);

      const Float64 depth = GrossDepth + (hasPanels ? PanelDepth : 0.0);
      if (!::IsLT(SacrificialDepth, depth))
      {
         report.AddError(_T("PGS.Deck.SacrificialDepthLessThanDepth"), _T("The sacrificial depth must be less than the depth of the deck."), { {_T("sacrificial depth"), SacrificialDepth}, {_T("depth"), depth} });
      }
   }

   if (WearingSurface == pgsTypes::wstSacrificialDepth)
   {
      RequireZeroOrMore(report, SacrificialDepth, _T("PGS.Deck.SacrificialDepth"), _T("The sacrificial depth"));
   }
   else if (bInputAsDepthAndDensity)
   {
      RequireZeroOrMore(report, OverlayDepth, _T("PGS.Deck.OverlayDepth"), _T("The depth of the overlay"));
      RequireZeroOrMore(report, OverlayDensity, _T("PGS.Deck.OverlayDensity"), _T("The unit weight of the overlay"));
   }
   else
   {
      RequireZeroOrMore(report, OverlayWeight, _T("PGS.Deck.OverlayWeight"), _T("The weight of the overlay"));
   }

   if (!IsConstantWidthDeck(DeckType)) // the others are as wide as the girders
   {
      for (size_t i = 0; i < DeckEdgePoints.size(); i++)
      {
         const auto& point = DeckEdgePoints[i];
         if (0 < i && point.Station < DeckEdgePoints[i - 1].Station)
         {
            report.AddError(_T("PGS.Deck.EdgePointOrder"), _T("The stations of the deck edge must be in increasing order."), { {_T("row"), i}, {_T("station"), point.Station} });
         }

         if (!::IsLT(-point.LeftEdge, point.RightEdge)) // LeftEdge is positive to the left
         {
            report.AddError(_T("PGS.Deck.EdgePointWidth"), _T("The right deck edge must be to the right of the left deck edge."), { {_T("row"), i}, {_T("left"), point.LeftEdge}, {_T("right"), point.RightEdge} });
         }
      }
   }
}

void CDeckDescription2::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Deck"));
   Float64 version = pStrLoad->GetVersion();


   DeckType = (pgsTypes::SupportedDeckType)(int)WBFL::System::Read<Float64>(pStrLoad, _T("SlabType"));

   TransverseConnectivity = (pgsTypes::AdjacentTransverseConnectivity)(int)WBFL::System::Read<Float64>(pStrLoad, _T("TransverseConnectivity"));

   GrossDepth = WBFL::System::Read<Float64>(pStrLoad, _T("GrossDepth"));

   IndexType nPoints = WBFL::System::ReadCount(pStrLoad, _T("DeckEdgePointCount"), WBFL::System::MaxCount);

   if ( 0 < nPoints )
   {
      pStrLoad->BeginUnit(_T("DeckEdgePoints"));
      for ( IndexType i = 0;i < nPoints; i++ )
      {
         CDeckPoint point;
         point.Load(pStrLoad,pProgress);
         DeckEdgePoints.push_back(point);
      }
      pStrLoad->EndUnit();
   }

   if (version < 4)
   {
      // removed in version 4
      const auto overhangEdgeDepthValue = WBFL::System::Read<Float64>(pStrLoad, _T("OverhangEdgeDepth"));
      OverhangEdgeDepth[pgsTypes::stLeft] = overhangEdgeDepthValue;
      OverhangEdgeDepth[pgsTypes::stRight] = overhangEdgeDepthValue;

      const auto overhangTaperTypeValue = WBFL::System::Read<Int32>(pStrLoad, _T("OverhangTaperType"));
      OverhangTaper[pgsTypes::stLeft] = (pgsTypes::DeckOverhangTaper)(overhangTaperTypeValue);
      OverhangTaper[pgsTypes::stRight] = (pgsTypes::DeckOverhangTaper)(overhangTaperTypeValue);
   }
   else
   {
      // added in version 4
      OverhangEdgeDepth[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("LeftOverhangEdgeDepth"));

      OverhangTaper[pgsTypes::stLeft] = (pgsTypes::DeckOverhangTaper)(WBFL::System::Read<Int32>(pStrLoad, _T("LeftOverhangTaperType")));

      OverhangEdgeDepth[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("RightOverhangEdgeDepth"));

      OverhangTaper[pgsTypes::stRight] = (pgsTypes::DeckOverhangTaper)(WBFL::System::Read<Int32>(pStrLoad, _T("RightOverhangTaperType")));
   }

   // Fillet was moved to bridge in version 3. Save fillet here for bridge to get later
   if (version < 3)
   {
      m_LegacyFillet = WBFL::System::Read<Float64>(pStrLoad, _T("Fillet"));
   }

   if (1 < version)
   {
      HaunchShape = (pgsTypes::HaunchShapeType)(WBFL::System::Read<Int32>(pStrLoad, _T("HaunchShape")));
   }

   PanelDepth = WBFL::System::Read<Float64>(pStrLoad, _T("PanelDepth"));

   PanelSupport = WBFL::System::Read<Float64>(pStrLoad, _T("PanelSupport"));

   WearingSurface = (pgsTypes::WearingSurfaceType)(WBFL::System::Read<Int32>(pStrLoad, _T("WearingSurfaceType")));

   bInputAsDepthAndDensity = WBFL::System::Read<bool>(pStrLoad, _T("InputAsDepthAndDensity"));

   if ( bInputAsDepthAndDensity )
   {
      OverlayDepth = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDepth"));

      OverlayDensity = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDensity"));

      Float64 g = WBFL::Units::System::GetGravitationalAcceleration();
      OverlayWeight = OverlayDepth*OverlayDensity*g;
   }
   else
   {
       // added in version 3.0
      OverlayWeight = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayWeight"));
   }

   SacrificialDepth = WBFL::System::Read<Float64>(pStrLoad, _T("SacrificialDepth"));

   // there was a bug in the PGSuper interface that allowed the sacrifical depth to
   // be greater than the gross/cast depth of the slab. Obviously this is incorrect.
   // If this is encountered in the input, fix it.
   if ( DeckType != pgsTypes::sdtNone && GrossDepth <= SacrificialDepth )
   {
      SacrificialDepth = GrossDepth/2;
   }

   Concrete.Load(pStrLoad,pProgress);

   pStrLoad->BeginUnit(_T("Condition"));
   Condition = (pgsTypes::ConditionFactorType)(WBFL::System::Read<Int32>(pStrLoad, _T("ConditionFactorType")));

   ConditionFactor = WBFL::System::Read<Float64>(pStrLoad, _T("ConditionFactor"));

   pStrLoad->EndUnit();

   DeckRebarData.Load(pStrLoad,pProgress);

   // in some 2.1 Beta versions we stored deck edge points for NoDeck and CompositeOverlay decks
   // these decks should have any points so clear them out right now.
   if ( IsConstantWidthDeck(DeckType) )
   {
      DeckEdgePoints.clear();
   }

   pStrLoad->EndUnit();

   // Not sure how this happened, but at least on regression test file (UserSelect.pgs) has negative
   // moment rebar data for a pier that doesn't exist. If it happened for that file, it is likely
   // to have happened for other files as well. When this data is encountered in other places in 
   // the software it causes a crash. This code block removes deck rebar data at piers that 
   // don't exist.
   g_NumPiers2 = m_pBridgeDesc->GetPierCount();
   std::vector<CDeckRebarData::NegMomentRebarData>::iterator new_end = std::remove_if(DeckRebarData.NegMomentRebar.begin(),DeckRebarData.NegMomentRebar.end(),MaxPierIdx2);
   DeckRebarData.NegMomentRebar.erase(new_end,DeckRebarData.NegMomentRebar.end());
}

void CDeckDescription2::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("Deck"),4.0);

   pStrSave->Property(_T("SlabType"), DeckType);
   pStrSave->Property(_T("TransverseConnectivity"), TransverseConnectivity); // added for version 14.0
   pStrSave->Property(_T("GrossDepth"), GrossDepth);

   pStrSave->Property(_T("DeckEdgePointCount"), (long)DeckEdgePoints.size());

   if ( 0 < DeckEdgePoints.size() )
   {
      pStrSave->BeginUnit(_T("DeckEdgePoints"),1.0);
      for(auto& point : DeckEdgePoints)
      {
         point.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit();
   }

   //pStrSave->Property(_T("OverhangEdgeDepth"), OverhangEdgeDepth); // removed in version 4
   //pStrSave->Property(_T("OverhangTaperType"), OverhangTaper); // removed in version 4
   pStrSave->Property(_T("LeftOverhangEdgeDepth"), OverhangEdgeDepth[pgsTypes::stLeft]); // added in version 4
   pStrSave->Property(_T("LeftOverhangTaperType"), OverhangTaper[pgsTypes::stLeft]); // added in version 4
   pStrSave->Property(_T("RightOverhangEdgeDepth"), OverhangEdgeDepth[pgsTypes::stRight]); // added in version 4
   pStrSave->Property(_T("RightOverhangTaperType"), OverhangTaper[pgsTypes::stRight]); // added in version 4

   pStrSave->Property(_T("HaunchShape"), HaunchShape);
   pStrSave->Property(_T("PanelDepth"), PanelDepth);
   pStrSave->Property(_T("PanelSupport"), PanelSupport);
   pStrSave->Property(_T("WearingSurfaceType"), WearingSurface);

   pStrSave->Property(_T("InputAsDepthAndDensity"), bInputAsDepthAndDensity);
   if ( bInputAsDepthAndDensity )
   {
      pStrSave->Property(_T("OverlayDepth"), OverlayDepth);
      pStrSave->Property(_T("OverlayDensity"), OverlayDensity);
   }
   else
   {
      pStrSave->Property(_T("OverlayWeight"), OverlayWeight);
   }

   pStrSave->Property(_T("SacrificialDepth"), SacrificialDepth);

   Concrete.Save(pStrSave,pProgress);

   pStrSave->BeginUnit(_T("Condition"),1.0);
   pStrSave->Property(_T("ConditionFactorType"), Condition);
   pStrSave->Property(_T("ConditionFactor"), ConditionFactor);
   pStrSave->EndUnit(); // Condition

   DeckRebarData.Save(pStrSave,pProgress);

   pStrSave->EndUnit();
}


void CDeckDescription2::SetBridgeDescription(CBridgeDescription2* pBridge)
{
   m_pBridgeDesc = pBridge;
}

const CBridgeDescription2* CDeckDescription2::GetBridgeDescription() const
{
   return m_pBridgeDesc;
}

void CDeckDescription2::SetDeckType(pgsTypes::SupportedDeckType deckType)
{
   if (DeckType != deckType)
   {
      DeckType = deckType;
      if (deckType == pgsTypes::sdtNone)
      {
         // deck just got changed to a "no deck" type.. 

         // first remove the deck casting event from the timeline
         // NOTE: If you are setting the deck type to an actual deck, you must set the deck casting activity in the timeline manager
         EventIndexType eventIdx = m_pBridgeDesc->GetTimelineManager()->GetCastDeckEventIndex();
         if (eventIdx != INVALID_INDEX)
         {
            CTimelineEvent* pEvent = m_pBridgeDesc->GetTimelineManager()->GetEventByIndex(eventIdx);
            ATLASSERT(pEvent->GetCastDeckActivity().IsEnabled());
            pEvent->GetCastDeckActivity().Enable(false);
         }

         // update the boundary conditions to be compatable
         CPierData2* pPier = m_pBridgeDesc->GetPier(0);
         while (pPier != nullptr)
         {
            auto bc = pPier->GetBoundaryConditionType();
            if (!IsNoDeckBoundaryCondition(bc))
            {
               pPier->SetBoundaryConditionType(GetNoDeckBoundaryCondition(bc));
            }

            auto pSpan = pPier->GetNextSpan();
            if (pSpan)
            {
               pPier = pSpan->GetNextPier();
            }
            else
            {
               pPier = nullptr;
            }
         }
      }
   }
}

pgsTypes::SupportedDeckType CDeckDescription2::GetDeckType() const
{
   return DeckType;
}

Float64 CDeckDescription2::GetMinWidth() const
{
   Float64 width = DBL_MAX;
   for(const auto& deckPoint : DeckEdgePoints)
   {
      width = Min(width,deckPoint.GetWidth());
   }
   return width;
}

Float64 CDeckDescription2::GetMaxWidth() const
{
   Float64 width = -DBL_MAX;
   for (const auto& deckPoint : DeckEdgePoints)
   {
      width = Max(width,deckPoint.GetWidth());
   }
   return width;
}

void CDeckDescription2::MakeCopy(const CDeckDescription2& rOther,bool bCopyDataOnly)
{
   if ( !bCopyDataOnly )
   {
      // If deck had an ID or Index, it would be copied here
   }

   DeckType                = rOther.DeckType;
   TransverseConnectivity  = rOther.TransverseConnectivity;

   GrossDepth              = rOther.GrossDepth;
   OverhangTaper           = rOther.OverhangTaper;
   OverhangEdgeDepth       = rOther.OverhangEdgeDepth;
   HaunchShape             = rOther.HaunchShape;
	OverlayWeight           = rOther.OverlayWeight;
   OverlayDensity          = rOther.OverlayDensity;
   OverlayDepth            = rOther.OverlayDepth;
   bInputAsDepthAndDensity = rOther.bInputAsDepthAndDensity;
	SacrificialDepth        = rOther.SacrificialDepth;
   WearingSurface          = rOther.WearingSurface;

   Concrete                = rOther.Concrete;

   PanelDepth              = rOther.PanelDepth;
   PanelSupport            = rOther.PanelSupport;

   Condition               = rOther.Condition;
   ConditionFactor         = rOther.ConditionFactor;

   DeckRebarData           = rOther.DeckRebarData;
   DeckEdgePoints          = rOther.DeckEdgePoints;
}

void CDeckDescription2::MakeAssignment(const CDeckDescription2& rOther)
{
   MakeCopy( rOther, false /*copy everything*/ );
}
