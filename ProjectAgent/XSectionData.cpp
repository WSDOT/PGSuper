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

/****************************************************************************
CLASS
   CXSectionData
****************************************************************************/

#include "stdafx.h"
#include <System/CheckedRead.h>
#include "ProjectAgent.h"
#include "XSectionData.h"
#include <Units\Convert.h>
#include <StdIo.h>

#include <IFace\Tools.h>
#include <IFace\Project.h>
#include <PsgLib\ConcreteLibraryEntry.h>

#include <WbflAtlExt.h>

////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
CXSectionData::CXSectionData()
{
   GdrSpacing = WBFL::Units::ConvertToSysUnits( 5.0, WBFL::Units::Measure::Feet );
   GdrSpacingMeasurement = Normal;
   GdrLineCount = 5;
   Girder = _T("");
   LeftTrafficBarrier = _T("");
   RightTrafficBarrier = _T("");
   GirderOrientation = pgsTypes::Plumb;

   DeckType               = pgsTypes::sdtCompositeCIP;
   TransverseConnectivity = pgsTypes::atcConnectedAsUnit; // only applicable if girder spacing is adjacent

   GrossDepth       = WBFL::Units::ConvertToSysUnits(  8.5, WBFL::Units::Measure::Inch );
   LeftOverhang     = WBFL::Units::ConvertToSysUnits(  1.5, WBFL::Units::Measure::Feet );
   RightOverhang    = WBFL::Units::ConvertToSysUnits(  1.5, WBFL::Units::Measure::Feet );
   SlabOffset       = WBFL::Units::ConvertToSysUnits( 10.0, WBFL::Units::Measure::Inch );
   Fillet           = WBFL::Units::ConvertToSysUnits( 0.75, WBFL::Units::Measure::Inch );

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

   WearingSurface = pgsTypes::wstSacrificialDepth;
   OverlayWeight    = WBFL::Units::ConvertToSysUnits( 25.0, WBFL::Units::Measure::PSF );
   SacrificialDepth = WBFL::Units::ConvertToSysUnits(  0.5, WBFL::Units::Measure::Inch );
   PanelDepth       = WBFL::Units::ConvertToSysUnits(  0.0, WBFL::Units::Measure::Inch );
   PanelSupport     = WBFL::Units::ConvertToSysUnits(  4.0, WBFL::Units::Measure::Inch );
                         // for horizontal shear capacity)

   OverhangTaper = pgsTypes::dotTopTopFlange;
   OverhangEdgeDepth = WBFL::Units::ConvertToSysUnits( 7.0, WBFL::Units::Measure::Inch );

   pLeftTrafficBarrierEntry = 0;
   pRightTrafficBarrierEntry = 0;
   pGirderEntry = 0;
}

CXSectionData::CXSectionData(const CXSectionData& rOther)
{
   MakeCopy(rOther);
}

CXSectionData::~CXSectionData()
{
}

//======================== OPERATORS  =======================================
CXSectionData& CXSectionData::operator= (const CXSectionData& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CXSectionData::operator == (const CXSectionData& rOther) const
{
   if ( DeckType == rOther.DeckType )
   {
      return false;
   }

   if ( TransverseConnectivity == rOther.TransverseConnectivity )
   {
      return false;
   }

   if ( !IsEqual( GdrSpacing, rOther.GdrSpacing ) )
   {
      return false;
   }

   if ( GdrSpacingMeasurement == rOther.GdrSpacingMeasurement )
   {
      return false;
   }

   if ( GdrLineCount != rOther.GdrLineCount )
   {
      return false;
   }

   if ( Girder != rOther.Girder )
   {
      return false;
   }

   if ( GirderOrientation != rOther.GirderOrientation )
   {
      return false;
   }

   if ( LeftTrafficBarrier != rOther.LeftTrafficBarrier )
   {
      return false;
   }

   if ( RightTrafficBarrier != rOther.RightTrafficBarrier )
   {
      return false;
   }

   if ( !IsEqual( GrossDepth, rOther.GrossDepth ) )
   {
      return false;
   }

   if ( !IsEqual( LeftOverhang, rOther.LeftOverhang ) )
   {
      return false;
   }

   if ( !IsEqual( RightOverhang, rOther.RightOverhang ) )
   {
      return false;
   }

   if ( !IsEqual( SlabOffset, rOther.SlabOffset ) )
   {
      return false;
   }

   if ( !IsEqual( Fillet, rOther.Fillet ) )
   {
      return false;
   }

   if ( SlabFc != rOther.SlabFc )
   {
      return false;
   }

   if ( !IsEqual( SlabWeightDensity, rOther.SlabWeightDensity ) )
   {
      return false;
   }

   if ( SlabStrengthDensity != rOther.SlabStrengthDensity )
   {
      return false;
   }

   if ( SlabMaxAggregateSize != rOther.SlabMaxAggregateSize )
   {
      return false;
   }

   if ( SlabEcK1 != rOther.SlabEcK1 )
   {
      return false;
   }

   if ( SlabEcK2 != rOther.SlabEcK2 )
   {
      return false;
   }

   if ( SlabCreepK1 != rOther.SlabCreepK1 )
   {
      return false;
   }

   if ( SlabCreepK2 != rOther.SlabCreepK2 )
   {
      return false;
   }

   if ( SlabShrinkageK1 != rOther.SlabShrinkageK1 )
   {
      return false;
   }

   if ( SlabShrinkageK2 != rOther.SlabShrinkageK2 )
   {
      return false;
   }

   if ( SlabUserEc != rOther.SlabUserEc )
   {
      return false;
   }

   if ( !IsEqual(SlabEc,rOther.SlabEc) )
   {
      return false;
   }

   if ( !IsEqual( OverlayWeight, rOther.OverlayWeight ) )
   {
      return false;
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

   return true;
}

bool CXSectionData::operator != (const CXSectionData& rOther) const
{
   return !operator==( rOther );
}

//======================== OPERATIONS =======================================
void CXSectionData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress, ILibrary* pLibrary)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("XSectionData"));
   Float64 version = pStrLoad->GetVersion();


   if ( version >= 3.0 )
   {
      DeckType = (pgsTypes::SupportedDeckType)(WBFL::System::Read<Int32>(pStrLoad, _T("SlabType")));
   }

   if ( version >= 12.0 )
   {
      TransverseConnectivity = (pgsTypes::AdjacentTransverseConnectivity)(int)WBFL::System::Read<Float64>(pStrLoad, _T("TransverseConnectivity"));
   }

   if ( version < 14.0 )
   {
      // had connectivity saved in version 12, but wrong default
      // use deck type from previous version to determine connectivity
      if ( DeckType==pgsTypes::sdtNone )
      {
         TransverseConnectivity = pgsTypes::atcConnectedRelativeDisplacement;
      }
      else
      {
         TransverseConnectivity = pgsTypes::atcConnectedAsUnit;
      }
   }

   GdrSpacing = WBFL::System::Read<Float64>(pStrLoad, _T("GdrSpacing"));

   if ( 10 < version )
   {
      GdrSpacingMeasurement = (MeasurementType)(WBFL::System::Read<Int32>(pStrLoad, _T("GdrSpacingMeasurement")));
   }

   GdrLineCount = static_cast<Int16>(WBFL::System::ReadCount(pStrLoad, _T("GdrLineCount"), WBFL::System::MaxCount));

   Girder = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Girder"));

   if ( version < 6.1 )
   {
      GirderOrientation = pgsTypes::Plumb;
   }
   else
   {
      GirderOrientation = (pgsTypes::GirderOrientationType)WBFL::System::Read<Int32>(pStrLoad, _T("GirderOrientation"));
   }

   if ( version < 15 )
   {
      LeftTrafficBarrier = WBFL::System::Read<std::_tstring>(pStrLoad, _T("TrafficBarrier"));
      RightTrafficBarrier = LeftTrafficBarrier;
   }
   else
   {
      LeftTrafficBarrier = WBFL::System::Read<std::_tstring>(pStrLoad, _T("LeftTrafficBarrier"));

      RightTrafficBarrier = WBFL::System::Read<std::_tstring>(pStrLoad, _T("RightTrafficBarrier"));
   }

   if (version < 4.0)
   {
      // Name of a library entry that specified the girder concrete used to be stored here.
      // Now concrete information is stored explicitely in the GirderData struct. 
      // We need to put it into a _T("safe") location so it can be retrieved later by GirderData.
      m_strGirderConcreteName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("GdrConcrete"));
   }

   GrossDepth = WBFL::System::Read<Float64>(pStrLoad, _T("GrossDepth"));

   if ( version < 6 )
   {
      const auto overhangValue = WBFL::System::Read<Float64>(pStrLoad, _T("Overhang"));
      LeftOverhang = overhangValue;
      RightOverhang = overhangValue;
   }
   else
   {
      LeftOverhang = WBFL::System::Read<Float64>(pStrLoad, _T("LeftOverhang"));

      RightOverhang = WBFL::System::Read<Float64>(pStrLoad, _T("RightOverhang"));
   }

   if ( 10 < version )
   {
      OverhangEdgeDepth = WBFL::System::Read<Float64>(pStrLoad, _T("OverhangEdgeDepth"));

      OverhangTaper = (pgsTypes::DeckOverhangTaper)(WBFL::System::Read<Int32>(pStrLoad, _T("OverhangTaperType")));
   }

   Fillet = WBFL::System::Read<Float64>(pStrLoad, _T("Fillet"));

   SlabOffset = WBFL::System::Read<Float64>(pStrLoad, _T("SlabOffset"));

   if ( version >= 3.0 )
   {
      PanelDepth = WBFL::System::Read<Float64>(pStrLoad, _T("PanelDepth"));

      PanelSupport = WBFL::System::Read<Float64>(pStrLoad, _T("PanelSupport"));
   }

   if ( version < 7 )
   {
      WearingSurface = pgsTypes::wstSacrificialDepth;
   }
   else if ( version < 13.0 )
   {
      WearingSurface = (WBFL::System::Read<bool>(pStrLoad, _T("FutureOverlay")) ? pgsTypes::wstFutureOverlay : 
               (DeckType == pgsTypes::sdtNone ? pgsTypes::wstOverlay : pgsTypes::wstSacrificialDepth));
   }
   else
   {
      WearingSurface = (pgsTypes::WearingSurfaceType)(WBFL::System::Read<Int32>(pStrLoad, _T("WearingSurfaceType")));

      // if deck type is none, wearing surface cannot be sacrificial depth
      // fix it if that happens
      if ( DeckType == pgsTypes::sdtNone && WearingSurface == pgsTypes::wstSacrificialDepth )
      {
         WearingSurface = pgsTypes::wstOverlay;
      }
   }

   OverlayDepth = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDepth"));

   OverlayDensity = WBFL::System::Read<Float64>(pStrLoad, _T("OverlayDensity"));
   Float64 g = WBFL::Units::System::GetGravitationalAcceleration();
   OverlayWeight = OverlayDensity*OverlayDepth*g;

   if ( version < 13 )
   {
      // if we don't have a future overlay, but overlay depth and density is non-zero
      // then we have a regular overlay
      if ( WearingSurface == pgsTypes::wstSacrificialDepth && (!IsZero(OverlayDepth) && !IsZero(OverlayDensity)) )
      {
         WearingSurface = pgsTypes::wstOverlay;
      }
   }

   SacrificialDepth = WBFL::System::Read<Float64>(pStrLoad, _T("SacrificialDepth"));

   if ( 4.0 <= version )
   {
      SlabFc = WBFL::System::Read<Float64>(pStrLoad, _T("SlabFc"));

      SlabWeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("SlabWeightDensity"));

      SlabStrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("SlabStrengthDensity"));

      SlabMaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("SlabMaxAggregateSize"));
   }
   else
   {
      // Slab concrete used to be stored in a library entry - need to get it out and 
      // make it local
      std::_tstring slab_concrete = WBFL::System::Read<std::_tstring>(pStrLoad, _T("SlabConcrete"));

      const ConcreteLibraryEntry* entry = pLibrary->GetConcreteEntry(slab_concrete.c_str());

      SlabFc = entry->GetFc();
      SlabWeightDensity = entry->GetWeightDensity();
      SlabStrengthDensity = entry->GetStrengthDensity();
      SlabMaxAggregateSize = entry->GetAggregateSize();
   }

   if ( 5.0 <= version )
   {
      SlabEcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("SlabK1"));
   }
   else
   {
      SlabEcK1 = 1.0;
   }

   if ( 8.0 <= version )
   {
      SlabUserEc = WBFL::System::Read<bool>(pStrLoad, _T("SlabUserEc"));

      SlabEc = WBFL::System::Read<Float64>(pStrLoad, _T("SlabEc"));
   }

   if ( version < 9.0 )
   {
      // this data was removed in unit 9.0... just read the data if it exists
      // and gobble it up.
      (void)WBFL::System::Read<std::_tstring>(pStrLoad, _T("DiaphragmLayout"));
      //DiaphragmLayout = OLE2T(var.bstrVal);
   }

   if ( 10.0 <= version )
   {
      DeckRebarData.Load(pStrLoad,pProgress);
   }

   pStrLoad->EndUnit();
}

void CXSectionData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   ATLASSERT(false); // should never get here

//   pStrSave->BeginUnit(_T("XSectionData"),15.0);
//
//   pStrSave->Property(_T("SlabType"), DeckType);
//   pStrSave->Property(_T("TransverseConnectivity"), TransverseConnectivity); // added for version 14.0
//   pStrSave->Property(_T("GdrSpacing"), GdrSpacing);
//   pStrSave->Property(_T("GdrSpacingMeasurement"), GdrSpacingMeasurement);
//   pStrSave->Property(_T("GdrLineCount"), GdrLineCount);
//   pStrSave->Property(_T("Girder"), Girder.c_str());
//   pStrSave->Property(_T("GirderOrientation"), GirderOrientation);
//   pStrSave->Property(_T("LeftTrafficBarrier"), LeftTrafficBarrier.c_str());
//   pStrSave->Property(_T("RightTrafficBarrier"), RightTrafficBarrier.c_str());
//   pStrSave->Property(_T("GrossDepth"), GrossDepth);
//   pStrSave->Property(_T("LeftOverhang"), LeftOverhang);
//   pStrSave->Property(_T("RightOverhang"), RightOverhang);
//   pStrSave->Property(_T("OverhangEdgeDepth"), OverhangEdgeDepth);
//   pStrSave->Property(_T("OverhangTaperType"), OverhangTaper);
//   pStrSave->Property(_T("Fillet"), Fillet);
//   pStrSave->Property(_T("SlabOffset"), SlabOffset);
//   pStrSave->Property(_T("PanelDepth"), PanelDepth);
//   pStrSave->Property(_T("PanelSupport"), PanelSupport);
////   pStrSave->Property(_T("FutureOverlay"), bFutureOverlay); // version 7, removed version 13
//   pStrSave->Property(_T("WearingSurfaceType"), WearingSurface);
//   pStrSave->Property(_T("OverlayDepth"), OverlayDepth);
//   pStrSave->Property(_T("OverlayDensity"), OverlayDensity);
//   pStrSave->Property(_T("SacrificialDepth"), SacrificialDepth);
//
//   // the following block changed for version 4.0
////   pStrSave->Property(_T("SlabConcrete"), SlabConcrete.c_str());
//   pStrSave->Property(_T("SlabFc"), SlabFc);
//   pStrSave->Property(_T("SlabWeightDensity"), SlabWeightDensity);
//   pStrSave->Property(_T("SlabStrengthDensity"), SlabStrengthDensity);
//   pStrSave->Property(_T("SlabMaxAggregateSize"), SlabMaxAggregateSize);
//   // added for verseion 5 
//   pStrSave->Property(_T("SlabK1"), SlabK1);
//   // added version 8
//   pStrSave->Property(_T("SlabUserEc"), SlabUserEc);
//   pStrSave->Property(_T("SlabEc"), SlabEc);
//
//   // Removed when unit number when to 9.0
////   pStrSave->Property(_T("DiaphragmLayout"), DiaphragmLayout.c_str());
//
//   // added when unit number when to 10
//   DeckRebarData.Save(pStrSave,pProgress);
//
//   pStrSave->EndUnit();
}
//======================== ACCESS     =======================================
//======================== INQUIRY    =======================================

////////////////////////// PROTECTED  ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
//======================== OPERATORS  =======================================
//======================== OPERATIONS =======================================
void CXSectionData::MakeCopy(const CXSectionData& rOther)
{
   // Add copy code here...
   DeckType       = rOther.DeckType;
   TransverseConnectivity = rOther.TransverseConnectivity;
   GdrSpacing        = rOther.GdrSpacing;
   GdrSpacingMeasurement = rOther.GdrSpacingMeasurement;
   GdrLineCount      = rOther.GdrLineCount;
   Girder            = rOther.Girder;
   GirderOrientation = rOther.GirderOrientation;
   LeftTrafficBarrier  = rOther.LeftTrafficBarrier;
   RightTrafficBarrier = rOther.RightTrafficBarrier;

   GrossDepth       = rOther.GrossDepth;
   LeftOverhang     = rOther.LeftOverhang;
   RightOverhang    = rOther.RightOverhang;
   OverhangTaper    = rOther.OverhangTaper;
   OverhangEdgeDepth = rOther.OverhangEdgeDepth;
	SlabOffset       = rOther.SlabOffset;
   Fillet           = rOther.Fillet;
	OverlayWeight    = rOther.OverlayWeight;
	SacrificialDepth = rOther.SacrificialDepth;
   WearingSurface   = rOther.WearingSurface;

   SlabFc                = rOther.SlabFc;
   SlabWeightDensity     = rOther.SlabWeightDensity;
   SlabStrengthDensity   = rOther.SlabStrengthDensity;
   SlabMaxAggregateSize  = rOther.SlabMaxAggregateSize;
   SlabEcK1              = rOther.SlabEcK1;
   SlabEcK2              = rOther.SlabEcK2;
   SlabCreepK1           = rOther.SlabCreepK1;
   SlabCreepK2           = rOther.SlabCreepK2;
   SlabShrinkageK1       = rOther.SlabShrinkageK1;
   SlabShrinkageK2       = rOther.SlabShrinkageK2;
   SlabUserEc            = rOther.SlabUserEc;
   SlabEc                = rOther.SlabEc;

   PanelDepth       = rOther.PanelDepth;
   PanelSupport     = rOther.PanelSupport;

   DeckRebarData = rOther.DeckRebarData;

   pLeftTrafficBarrierEntry = rOther.pLeftTrafficBarrierEntry;
   pRightTrafficBarrierEntry = rOther.pRightTrafficBarrierEntry;
   pGirderEntry         = rOther.pGirderEntry;
}

void CXSectionData::MakeAssignment(const CXSectionData& rOther)
{
   MakeCopy( rOther );
}

//======================== ACCESS     =======================================
//======================== INQUIRY    =======================================

////////////////////////// PRIVATE    ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
//======================== OPERATORS  =======================================
//======================== OPERATIONS =======================================
//======================== ACCESS     =======================================
//======================== INQUERY    =======================================
