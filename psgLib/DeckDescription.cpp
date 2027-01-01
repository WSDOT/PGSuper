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
#include <PsgLib\DeckDescription.h>
#include "BridgeDescription.h"
#include <Units\Convert.h>
#include <StdIo.h>

#include <IFace\Tools.h>
#include <IFace\Project.h>

#include <WbflAtlExt.h>

/****************************************************************************
CLASS
   CDeckDescription
****************************************************************************/


CDeckDescription::CDeckDescription()
{
   DeckType               = pgsTypes::sdtCompositeCIP;
   TransverseConnectivity = pgsTypes::atcConnectedAsUnit; // only applicable if girder spacing is adjacent

   GrossDepth       = WBFL::Units::ConvertToSysUnits(  8.5, WBFL::Units::Measure::Inch );
   Fillet           = WBFL::Units::ConvertToSysUnits( 0.75, WBFL::Units::Measure::Inch );

   SlabConcreteType     = pgsTypes::Normal;
   SlabFc               = WBFL::Units::ConvertToSysUnits(4.,WBFL::Units::Measure::KSI);
   SlabStrengthDensity  = WBFL::Units::ConvertToSysUnits(160.,WBFL::Units::Measure::LbfPerFeet3);
   SlabWeightDensity    = WBFL::Units::ConvertToSysUnits(160.,WBFL::Units::Measure::LbfPerFeet3);
   SlabMaxAggregateSize = WBFL::Units::ConvertToSysUnits(0.75,WBFL::Units::Measure::Inch);
   SlabEcK1             = 1.0;
   SlabEcK2             = 1.0;
   SlabCreepK1          = 1.0;
   SlabCreepK2          = 1.0;
   SlabShrinkageK1      = 1.0;
   SlabShrinkageK2      = 1.0;
   SlabUserEc           = false;
   SlabEc               = WBFL::Units::ConvertToSysUnits(4200.,WBFL::Units::Measure::KSI);
   SlabHasFct           = false;
   SlabFct              = 0.0;

   WearingSurface = pgsTypes::wstSacrificialDepth;
   bInputAsDepthAndDensity = false;
   OverlayWeight  = WBFL::Units::ConvertToSysUnits( 25.0, WBFL::Units::Measure::PSF );
   OverlayDensity = 0;
   OverlayDepth = 0;
   SacrificialDepth = WBFL::Units::ConvertToSysUnits(  0.5, WBFL::Units::Measure::Inch );
   PanelDepth       = WBFL::Units::ConvertToSysUnits(  0.0, WBFL::Units::Measure::Inch );
   PanelSupport     = WBFL::Units::ConvertToSysUnits(  4.0, WBFL::Units::Measure::Inch );
                         // for horizontal shear capacity)

   OverhangTaper = pgsTypes::dotTopTopFlange;
   OverhangEdgeDepth = WBFL::Units::ConvertToSysUnits( 7.0, WBFL::Units::Measure::Inch );

   Condition = pgsTypes::cfGood;
   ConditionFactor = 1.0;

   m_pBridgeDesc = nullptr;
}

bool CDeckDescription::operator == (const CDeckDescription& rOther) const
{
   if ( DeckType != rOther.DeckType )
      return false;

   if ( TransverseConnectivity != rOther.TransverseConnectivity )
      return false;

   if ( !IsEqual( GrossDepth, rOther.GrossDepth ) )
      return false;

   if ( OverhangTaper != rOther.OverhangTaper )
      return false;

   if ( !IsEqual( OverhangEdgeDepth, rOther.OverhangEdgeDepth ) )
      return false;

   if ( !IsEqual( Fillet, rOther.Fillet ) )
      return false;

   if ( SlabFc != rOther.SlabFc )
      return false;

   if ( !IsEqual( SlabWeightDensity, rOther.SlabWeightDensity ) )
      return false;

   if ( SlabStrengthDensity != rOther.SlabStrengthDensity )
      return false;

   if ( SlabMaxAggregateSize != rOther.SlabMaxAggregateSize )
      return false;

   if ( SlabEcK1 != rOther.SlabEcK1 )
      return false;

   if ( SlabEcK2 != rOther.SlabEcK2 )
      return false;

   if ( SlabCreepK1 != rOther.SlabCreepK1 )
      return false;

   if ( SlabCreepK2 != rOther.SlabCreepK2 )
      return false;

   if ( SlabShrinkageK1 != rOther.SlabShrinkageK1 )
      return false;

   if ( SlabShrinkageK2 != rOther.SlabShrinkageK2 )
      return false;

   if ( SlabUserEc != rOther.SlabUserEc )
      return false;

   if ( !IsEqual(SlabEc,rOther.SlabEc) )
      return false;

   if ( SlabHasFct != rOther.SlabHasFct )
      return false;

   if ( SlabHasFct && !IsEqual(SlabFct,rOther.SlabFct) )
      return false;

   if (bInputAsDepthAndDensity != rOther.bInputAsDepthAndDensity)
   {
      return false;
   }

   if (bInputAsDepthAndDensity)
   {
      if ( !IsEqual( OverlayDepth, rOther.OverlayDepth ) )
         return false;

      if ( !IsEqual( OverlayDensity, rOther.OverlayDensity ) )
         return false;

      ATLASSERT(IsEqual(OverlayWeight, rOther.OverlayWeight )); // Sanity check. This should have been computed and synched elsewhere
   }
   else
   {
      if ( !IsEqual( OverlayWeight, rOther.OverlayWeight ) )
         return false;
   }

	if ( !IsEqual( SacrificialDepth, rOther.SacrificialDepth ) )
      return false;

   if ( PanelDepth != rOther.PanelDepth )
      return false;

   if ( PanelSupport != rOther.PanelSupport )
      return false;

   if ( DeckRebarData != rOther.DeckRebarData )
      return false;

   if ( WearingSurface != rOther.WearingSurface )
      return false;

   if ( DeckEdgePoints != rOther.DeckEdgePoints )
      return false;

   if ( Condition != rOther.Condition )
      return false;

   if ( !IsEqual(ConditionFactor,rOther.ConditionFactor) )
      return false;

   return true;
}

bool CDeckDescription::operator != (const CDeckDescription& rOther) const
{
   return !operator==( rOther );
}

//======================== OPERATIONS =======================================

// this global and free function are used to clean up neg moment rebar data
// during load. See information at bottom of Load method
PierIndexType g_NumPiers;
bool MaxPierIdx(CDeckRebarData::NegMomentRebarData& rebarData)
{
   return g_NumPiers <= rebarData.PierIdx;
}

void CDeckDescription::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress,pgsTypes::SlabOffsetType* pSlabOffsetType,Float64* pSlabOffset)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Deck"));
   Float64 version = pStrLoad->GetVersion();


   DeckType = (pgsTypes::SupportedDeckType)(int)WBFL::System::Read<Float64>(pStrLoad, _T("SlabType"));

   TransverseConnectivity = (pgsTypes::AdjacentTransverseConnectivity)(int)WBFL::System::Read<Float64>(pStrLoad, _T("TransverseConnectivity"));

   GrossDepth = WBFL::System::Read<Float64>(pStrLoad, _T("GrossDepth"));

   if ( version < 2 )
   {
      Float64 LeftOverhang = WBFL::System::Read<Float64>(pStrLoad, _T("LeftOverhang"));

      Float64 RightOverhang = WBFL::System::Read<Float64>(pStrLoad, _T("RightOverhang"));

      // make this into a deck edge point
      GirderIndexType nGirders  = m_pBridgeDesc->GetSpan(0)->GetGirderCount();
      Float64 spacing = m_pBridgeDesc->GetSpan(0)->GetGirderSpacing(pgsTypes::metStart)->GetGirderSpacing(0);
      CDeckPoint point;
      point.LeftEdge  = LeftOverhang  + (nGirders-1)*spacing/2;
      point.RightEdge = RightOverhang + (nGirders-1)*spacing/2;
      point.Station = 0;
      point.MeasurementType      = pgsTypes::omtBridge;
      point.LeftTransitionType   = pgsTypes::dptLinear;
      point.RightTransitionType  = pgsTypes::dptLinear;
      DeckEdgePoints.push_back(point);
   }
   else
   {
      IndexType nPoints = WBFL::System::ReadCount(pStrLoad, _T("DeckEdgePointCount"), WBFL::System::MaxCount);

      if ( 0 < nPoints && nPoints != INVALID_INDEX )
      {
         pStrLoad->BeginUnit(_T("DeckEdgePoints"));
         for ( IndexType i = 0; i < nPoints; i++ )
         {
            CDeckPoint point;
            point.Load(pStrLoad,pProgress);
            DeckEdgePoints.push_back(point);
         }
         pStrLoad->EndUnit();
      }
   }

   OverhangEdgeDepth = WBFL::System::Read<Float64>(pStrLoad, _T("OverhangEdgeDepth"));

   OverhangTaper = (pgsTypes::DeckOverhangTaper)(WBFL::System::Read<Int32>(pStrLoad, _T("OverhangTaperType")));

   Fillet = WBFL::System::Read<Float64>(pStrLoad, _T("Fillet"));

   if ( version < 4 )
   {
      // slab offset was moved up to the bridge level with version 4 of this data block
      // if this version is less than 4, read the slab offset and pass it upstream with
      // the supplied pointer. Slab offset is for the entire bridge
      *pSlabOffset = WBFL::System::Read<Float64>(pStrLoad, _T("SlabOffset"));
      *pSlabOffsetType = pgsTypes::sotBridge;
   }

   PanelDepth = WBFL::System::Read<Float64>(pStrLoad, _T("PanelDepth"));

   PanelSupport = WBFL::System::Read<Float64>(pStrLoad, _T("PanelSupport"));

   WearingSurface = (pgsTypes::WearingSurfaceType)(WBFL::System::Read<Int32>(pStrLoad, _T("WearingSurfaceType")));

   if ( version < 3.0 )
   {
      OverlayDepth = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDepth"));

      OverlayDensity = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDensity"));

      Float64 g = WBFL::Units::System::GetGravitationalAcceleration();
      OverlayWeight = OverlayDepth*OverlayDensity*g;

      bInputAsDepthAndDensity = true;
   }
   else
   {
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

  }

   SacrificialDepth = WBFL::System::Read<Float64>(pStrLoad, _T("SacrificialDepth"));

   // there was a bug in the PGSuper interface that allowed the sacrifical depth to
   // be greater than the gross/cast depth of the slab. Obviously this is incorrect.
   // If this is encountered in the input, fix it.
   if (DeckType != pgsTypes::sdtNone && GrossDepth <= SacrificialDepth)
   {
      SacrificialDepth = GrossDepth / 2;
   }

   if ( version < 6 )
   {
      SlabFc = WBFL::System::Read<Float64>(pStrLoad, _T("SlabFc"));

      SlabWeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("SlabWeightDensity"));

      SlabStrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("SlabStrengthDensity"));

      SlabMaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("SlabMaxAggregateSize"));

      SlabEcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("SlabK1"));

      SlabUserEc = WBFL::System::Read<bool>(pStrLoad, _T("SlabUserEc"));

      SlabEc = WBFL::System::Read<Float64>(pStrLoad, _T("SlabEc"));
   }
   else
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("SlabConcrete"));

      SlabConcreteType = (pgsTypes::ConcreteType)WBFL::LRFD::ConcreteUtil::GetTypeFromTypeName(WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type")).c_str());

      SlabFc = WBFL::System::Read<Float64>(pStrLoad, _T("Fc"));

      SlabWeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

      SlabStrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

      SlabMaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggregateSize"));

      SlabEcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK1"));

      SlabEcK2 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK2"));

      SlabCreepK1 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK1"));

      SlabCreepK2 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK2"));

      SlabShrinkageK1 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK1"));

      SlabShrinkageK2 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK2"));

      SlabUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

      if ( SlabUserEc )
      {
         SlabEc = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
      }

      if ( SlabConcreteType != pgsTypes::Normal )
      {
         SlabHasFct = WBFL::System::Read<bool>(pStrLoad, _T("HasFct"));

         if ( SlabHasFct )
         {
            SlabFct = WBFL::System::Read<Float64>(pStrLoad, _T("Fct"));
         }
      }

      pStrLoad->EndUnit(); // SlabConcrete
   } 

   if ( 4 < version )
   {
      pStrLoad->BeginUnit(_T("Condition"));
      Condition = (pgsTypes::ConditionFactorType)(WBFL::System::Read<Int32>(pStrLoad, _T("ConditionFactorType")));

      ConditionFactor = WBFL::System::Read<Float64>(pStrLoad, _T("ConditionFactor"));
   
      pStrLoad->EndUnit();
   }

   DeckRebarData.Load(pStrLoad,pProgress);

   // in some 2.1 Beta versions we stored deck edge points for NoDeck and CompositeOverlay decks
   // these decks should have any points so clear them out right now.
   if ( IsConstantWidthDeck(DeckType) )
      DeckEdgePoints.clear();

   pStrLoad->EndUnit();

   // Not sure how this happened, but at least on regression test file (UserSelect.pgs) has negative
   // moment rebar data for a pier that doesn't exist. If it happened for that file, it is likely
   // to have happened for other files as well. When this data is encountered in other places in 
   // the software it causes a crash. This code block removes deck rebar data at piers that 
   // don't exist.
   g_NumPiers = m_pBridgeDesc->GetPierCount();
   std::vector<CDeckRebarData::NegMomentRebarData>::iterator new_end = std::remove_if(DeckRebarData.NegMomentRebar.begin(),DeckRebarData.NegMomentRebar.end(),MaxPierIdx);
   DeckRebarData.NegMomentRebar.erase(new_end,DeckRebarData.NegMomentRebar.end());
}

void CDeckDescription::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("Deck"),6.0);

   pStrSave->Property(_T("SlabType"), DeckType);
   pStrSave->Property(_T("TransverseConnectivity"), TransverseConnectivity); // added for version 14.0
   pStrSave->Property(_T("GrossDepth"), GrossDepth);

   pStrSave->Property(_T("DeckEdgePointCount"), (long)DeckEdgePoints.size());

   if ( 0 < DeckEdgePoints.size() )
   {
      pStrSave->BeginUnit(_T("DeckEdgePoints"),1.0);
      std::vector<CDeckPoint>::iterator iter(DeckEdgePoints.begin());
      std::vector<CDeckPoint>::iterator end(DeckEdgePoints.end());
      for ( ; iter != end; iter++ )
      {
         CDeckPoint& point = *iter;
         point.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit();
   }

   pStrSave->Property(_T("OverhangEdgeDepth"), OverhangEdgeDepth);
   pStrSave->Property(_T("OverhangTaperType"), OverhangTaper);
   pStrSave->Property(_T("Fillet"), Fillet);
   //pStrSave->Property(_T("SlabOffset"), SlabOffset); // removed in version 4 (moved up to bridge level)
   pStrSave->Property(_T("PanelDepth"), PanelDepth);
   pStrSave->Property(_T("PanelSupport"), PanelSupport);
   pStrSave->Property(_T("WearingSurfaceType"), WearingSurface);

   pStrSave->Property(_T("InputAsDepthAndDensity"), bInputAsDepthAndDensity); // added in version 3.0
   if ( bInputAsDepthAndDensity )
   {
      pStrSave->Property(_T("OverlayDepth"), OverlayDepth);
      pStrSave->Property(_T("OverlayDensity"), OverlayDensity);
   }
   else
   {
      pStrSave->Property(_T("OverlayWeight"), OverlayWeight); // added in version 3.0
   }

   pStrSave->Property(_T("SacrificialDepth"), SacrificialDepth);

   // Added in version 6
   // new parameters are Unit, SlabConcreteType, SlabHasFct, and SlabFct
   pStrSave->BeginUnit(_T("SlabConcrete"),1.0);

      pStrSave->Property(_T("Type"), WBFL::LRFD::ConcreteUtil::GetTypeName((WBFL::Materials::ConcreteType)SlabConcreteType,false).c_str());
      pStrSave->Property(_T("Fc"), SlabFc);
      pStrSave->Property(_T("WeightDensity"), SlabWeightDensity);
      pStrSave->Property(_T("StrengthDensity"), SlabStrengthDensity);
      pStrSave->Property(_T("MaxAggregateSize"), SlabMaxAggregateSize);
      pStrSave->Property(_T("EcK1"), SlabEcK1);
      pStrSave->Property(_T("EcK2"), SlabEcK2);
      pStrSave->Property(_T("CreepK1"), SlabCreepK1); 
      pStrSave->Property(_T("CreepK2"), SlabCreepK2);
      pStrSave->Property(_T("ShrinkageK1"), SlabShrinkageK1); 
      pStrSave->Property(_T("ShrinkageK2"), SlabShrinkageK2);
      pStrSave->Property(_T("UserEc"), SlabUserEc);

      if ( SlabUserEc )
         pStrSave->Property(_T("Ec"), SlabEc);

      if ( SlabConcreteType != pgsTypes::Normal )
      {
         pStrSave->Property(_T("HasFct"), SlabHasFct);
         
         if ( SlabHasFct )
            pStrSave->Property(_T("Fct"), SlabFct);
      }

   pStrSave->EndUnit();

   // Added in version 5
   pStrSave->BeginUnit(_T("Condition"),1.0);
   pStrSave->Property(_T("ConditionFactorType"), Condition);
   pStrSave->Property(_T("ConditionFactor"), ConditionFactor);
   pStrSave->EndUnit(); // Condition

   DeckRebarData.Save(pStrSave,pProgress);

   pStrSave->EndUnit();
}


void CDeckDescription::SetBridgeDescription(const CBridgeDescription* pBridge)
{
   m_pBridgeDesc = pBridge;
}

const CBridgeDescription* CDeckDescription::GetBridgeDescription() const
{
   return m_pBridgeDesc;
}
