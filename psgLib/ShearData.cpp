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
#include <System/InputRules.h>
#include <PsgLib\ShearData.h>
#include <LRFD\RebarPool.h>
#include <PsgLib/GirderLibraryEntry.h>
#include <Units\Convert.h>
#include <StdIo.h>
#include <StrData.cpp>
#include <atlbase.h>
#include <algorithm>

auto HorizontalInterfaceZoneDataLess = [](const auto& a, const auto& b) {return a.ZoneNum < b.ZoneNum; };

CShearData::CShearData():
ShearBarType(WBFL::Materials::Rebar::Type::A615),
ShearBarGrade(WBFL::Materials::Rebar::Grade::Grade60),
bIsRoughenedSurface(true),
bAreZonesSymmetrical(true),
bUsePrimaryForSplitting(true),
SplittingBarSize(WBFL::Materials::Rebar::Size::bsNone),
SplittingBarSpacing(0),
SplittingZoneLength(0),
nSplittingBars(0),
ConfinementBarSize(WBFL::Materials::Rebar::Size::bsNone),
ConfinementBarSpacing(0),
ConfinementZoneLength(0)
{
   // make sure we have at least one primary and horiz inter zone
   CShearZoneData tmp;
   tmp.ZoneNum = 0;
   tmp.ZoneLength = Float64_Max;
   ShearZones.push_back(tmp);

   CHorizontalInterfaceZoneData htmp;
   htmp.ZoneNum = 0;
   htmp.ZoneLength = Float64_Max;
   HorizontalInterfaceZones.push_back(htmp);
}

CShearData::~CShearData()
{
}

bool CShearData::operator == (const CShearData& rOther) const
{
   if ( ShearZones != rOther.ShearZones )
   {
      return false;
   }

   if ( bIsRoughenedSurface != rOther.bIsRoughenedSurface )
   {
      return false;
   }

   if ( ShearBarGrade != rOther.ShearBarGrade )
   {
      return false;
   }

   if ( ShearBarType != rOther.ShearBarType )
   {
      return false;
   }

   if ( HorizontalInterfaceZones != rOther.HorizontalInterfaceZones )
   {
      return false;
   }

   if ( bAreZonesSymmetrical != rOther.bAreZonesSymmetrical )
   {
      return false;
   }

   if ( bUsePrimaryForSplitting != rOther.bUsePrimaryForSplitting )
   {
      return false;
   }

   if ( SplittingBarSize != rOther.SplittingBarSize )
   {
      return false;
   }

   if ( SplittingBarSpacing != rOther.SplittingBarSpacing )
   {
      return false;
   }

   if ( SplittingZoneLength != rOther.SplittingZoneLength )
   {
      return false;
   }

   if ( nSplittingBars != rOther.nSplittingBars )
   {
      return false;
   }

   if ( ConfinementBarSize != rOther.ConfinementBarSize )
   {
      return false;
   }

   if ( ConfinementBarSpacing != rOther.ConfinementBarSpacing )
   {
      return false;
   }

   if ( ConfinementZoneLength != rOther.ConfinementZoneLength )
   {
      return false;
   }

   return true;
}

bool CShearData::operator != (const CShearData& rOther) const
{
   return !operator==( rOther );
}

HRESULT CShearData::Load(WBFL::System::IStructuredLoad* pStrLoad)
{
   USES_CONVERSION;

   HRESULT hr = S_OK;

   pStrLoad->BeginUnit(_T("ShearData"));  // named this for historical reasons
   Float64 version = pStrLoad->GetVersion();

   if ( 5.0 <= version && version < 7)
   {
      std::_tstring strRebarMaterial;
      pStrLoad->Property(_T("RebarType"),&strRebarMaterial); // throw out old material string
   }

   // These were data members prior to version 8. Now they are needed for conversion
   WBFL::Materials::Rebar::Size legacy_ConfinementBarSize(WBFL::Materials::Rebar::Size::bsNone);
   Uint32         NumConfinementZones(0);
   bool           bDoStirrupsEngageDeck(true);
   WBFL::Materials::Rebar::Size TopFlangeBarSize(WBFL::Materials::Rebar::Size::bsNone);
   Float64        TopFlangeBarSpacing(0.0);

   if ( version < 8 )
   {
      if ( version < 7 )
      {
         legacy_ConfinementBarSize = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("ConfinementBarSize")).Size;
      }
      else
      {
         Uint32 key;
         pStrLoad->Property(_T("ConfinementBarSize"), &key );
         legacy_ConfinementBarSize = WBFL::Materials::Rebar::Size(key);
      }

      pStrLoad->Property(_T("ConfinementZone"), &NumConfinementZones );

      if (3.0 < version)
      {
         pStrLoad->Property(_T("DoStirrupsEngageDeck"), &bDoStirrupsEngageDeck );
      }
   }

   if (5.0 < version) // added in version 6.0
   {
      pStrLoad->Property(_T("IsRoughenedSurface"), &bIsRoughenedSurface );
   }

   if ( version < 8 )
   {
      if ( version < 7 )
      {
         if ( 2 < version ) // added in version 3
         {
            TopFlangeBarSize = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("TopFlangeBarSize")).Size;
         }
      }
      else
      {
         Int32 key;
         pStrLoad->Property(_T("TopFlangeBarSize"), &key );
         TopFlangeBarSize = WBFL::Materials::Rebar::Size(key);
      }

      pStrLoad->Property(_T("TopFlangeBarSpacing"), &TopFlangeBarSpacing );
   }

   if ( 6 < version )
   {
      Int32 key;
      pStrLoad->Property(_T("ShearBarType"), &key );
      ShearBarType = WBFL::Materials::Rebar::Type(key);

      pStrLoad->Property(_T("ShearBarGrade"), &key );
      ShearBarGrade = WBFL::Materials::Rebar::Grade(key);
   }

   if ( 8 < version ) // added in version 9
   {
      pStrLoad->Property(_T("AreZonesSymmetrical"), &bAreZonesSymmetrical );
      pStrLoad->Property(_T("UsePrimaryForSplitting"), &bUsePrimaryForSplitting );
   }

   bool bConvertToVersion9 = (version < 9);

   // Shear zones
   ShearZones.clear();

   Int32 zcnt;
   hr = pStrLoad->Property(_T("ZoneCount"), &zcnt );
   if ( FAILED(hr) )
   {
      return hr;
   }

   for ( int i = 0; i < zcnt; i++ )
   {
      CShearZoneData zd;
      hr = zd.Load(pStrLoad, bConvertToVersion9, legacy_ConfinementBarSize, NumConfinementZones, bDoStirrupsEngageDeck);
      if ( FAILED(hr) )
      {
         return hr;
      }

      ShearZones.push_back( zd );
   }
   
   std::sort( ShearZones.begin(), ShearZones.end(), ShearZoneDataLess() );

   // there was a bug in the grid control that made the length of the last zone 0 when it should be Float64_Max
   // to represent "to mid-span" or "to end girder")
   if ( 0 < ShearZones.size() )
   {
      if ( IsEqual(ShearZones.back().ZoneLength,0.0) )
      {
         ShearZones.back().ZoneLength = Float64_Max;
      }

      // there was a bug that sometimes made the first zone begin at zone index 1
      // make sure the zone indexes are correct
      if ( ShearZones.front().ZoneNum != 0 )
      {
         Uint32 zoneIdx = 0;
         for(auto& sd : ShearZones)
         {
            sd.ZoneNum = zoneIdx++;
         }
      }
   }

   if (bConvertToVersion9)
   {
      // Last thing is old "top flange" bars
      if (TopFlangeBarSize != WBFL::Materials::Rebar::Size::bsNone && TopFlangeBarSpacing > 0.0)
      {
         // should be an existing zone extended to mid-girder
         CHorizontalInterfaceZoneData& rzhdat = HorizontalInterfaceZones.front();
         rzhdat.BarSize = TopFlangeBarSize;
         rzhdat.BarSpacing = TopFlangeBarSpacing;
         rzhdat.nBars = 2; // this was hard-coded previously
      }
   }
   else // Stuff added in version 9 and after...
   {
      // Horizontal interface shear zones
      HorizontalInterfaceZones.clear();

      hr = pStrLoad->Property(_T("HorizZoneCount"), &zcnt );
      if ( FAILED(hr) )
      {
         return hr;
      }

      for ( int i = 0; i < zcnt; i++ )
      {
         CHorizontalInterfaceZoneData zd;
         hr = zd.Load(pStrLoad);
         if ( FAILED(hr) )
         {
            return hr;
         }

         HorizontalInterfaceZones.push_back( zd );
      }
      
      std::sort(HorizontalInterfaceZones.begin(), HorizontalInterfaceZones.end(), HorizontalInterfaceZoneDataLess);

      // there was a bug in the grid control that made the length of the last zone 0 when it should be Float64_Max
      // to represent "to mid-span" or "to end girder")
      if ( 0 < HorizontalInterfaceZones.size() )
      {
         if ( IsEqual(HorizontalInterfaceZones.back().ZoneLength,0.0) )
         {
            HorizontalInterfaceZones.back().ZoneLength = Float64_Max;
         }

         // there was a bug that sometimes made the first zone begin at zone index 1
         // make sure the zone indexes are correct
         if ( HorizontalInterfaceZones.front().ZoneNum != 0 )
         {
            ZoneIndexType zoneIdx = 0;
            for (auto& zd : HorizontalInterfaceZones)
            {
               zd.ZoneNum = zoneIdx++;
            }
         }
      }

      Int32 key;
      pStrLoad->Property(_T("SplittingBarSize"), &key );
      SplittingBarSize = WBFL::Materials::Rebar::Size(key);

      pStrLoad->Property(_T("SplittingBarSpacing"), &SplittingBarSpacing );
      pStrLoad->Property(_T("SplittingZoneLength"), &SplittingZoneLength );
      pStrLoad->Property(_T("nSplittingBars"), &nSplittingBars );

      pStrLoad->Property(_T("ConfinementBarSize"), &key );
      ConfinementBarSize = WBFL::Materials::Rebar::Size(key);

      pStrLoad->Property(_T("ConfinementBarSpacing"), &ConfinementBarSpacing );
      pStrLoad->Property(_T("ConfinementZoneLength"), &ConfinementZoneLength );
   }

   pStrLoad->EndUnit();

   return hr;
}

HRESULT CShearData::Save(WBFL::System::IStructuredSave* pStrSave)
{
   HRESULT hr = S_OK;


   pStrSave->BeginUnit(_T("ShearData"),9.0);

   pStrSave->Property(_T("IsRoughenedSurface"),bIsRoughenedSurface);

   pStrSave->Property(_T("ShearBarType"), (Uint32)ShearBarType);
   pStrSave->Property(_T("ShearBarGrade"), (Uint32)ShearBarGrade);

   pStrSave->Property(_T("AreZonesSymmetrical"), bAreZonesSymmetrical );
   pStrSave->Property(_T("UsePrimaryForSplitting"), bUsePrimaryForSplitting );

   pStrSave->Property(_T("ZoneCount"), (Int32)ShearZones.size() );

   ShearZoneIterator i;
   for ( i = ShearZones.begin(); i != ShearZones.end(); i++ )
   {
      CShearZoneData& pd = *i;
      hr = pd.Save(pStrSave);
      if ( FAILED(hr) )
      {
         return hr;
      }
   }

   pStrSave->Property(_T("HorizZoneCount"), (Int32)HorizontalInterfaceZones.size() );

#if defined _DEBUG
   ZoneIndexType zoneIdx = 0;
#endif
   HorizontalInterfaceZoneIterator ih;
   for ( ih = HorizontalInterfaceZones.begin(); ih != HorizontalInterfaceZones.end(); ih++ )
   {
      CHorizontalInterfaceZoneData& rd = *ih;

      ATLASSERT(rd.ZoneNum == zoneIdx++);

      hr = rd.Save( pStrSave);
      if ( FAILED(hr) )
      {
         return hr;
      }
   }

   pStrSave->Property(_T("SplittingBarSize"), (Uint32)SplittingBarSize );
   pStrSave->Property(_T("SplittingBarSpacing"), SplittingBarSpacing );
   pStrSave->Property(_T("SplittingZoneLength"), SplittingZoneLength );
   pStrSave->Property(_T("nSplittingBars"), nSplittingBars );

   pStrSave->Property(_T("ConfinementBarSize"), (Uint32)ConfinementBarSize );
   pStrSave->Property(_T("ConfinementBarSpacing"), ConfinementBarSpacing );
   pStrSave->Property(_T("ConfinementZoneLength"), ConfinementZoneLength );

   pStrSave->EndUnit();

   return hr;
}

void CShearData::CopyGirderEntryData(const GirderLibraryEntry& rGird)
{
   ATLASSERT(false); // should never get here
   //*this = rGird.GetShearData();
}

CShearData2 CShearData::Convert() const
{
   CShearData2 shearData;
   shearData.ShearBarType  = ShearBarType;
   shearData.ShearBarGrade = ShearBarGrade;

   shearData.bIsRoughenedSurface = bIsRoughenedSurface;
   shearData.bAreZonesSymmetrical = true;
   shearData.bUsePrimaryForSplitting = true;

   ShearZoneConstIterator zoneIter(ShearZones.begin());
   ShearZoneConstIterator zoneIterEnd(ShearZones.end());
   shearData.ShearZones.clear();
   for ( ; zoneIter != zoneIterEnd; zoneIter++ )
   {
      const CShearZoneData& zd = *zoneIter;
      CShearZoneData2 zoneData = zd.Convert();
      shearData.ShearZones.push_back( zoneData );
   }

   shearData.HorizontalInterfaceZones = HorizontalInterfaceZones;
   
   shearData.SplittingBarSize    = SplittingBarSize;
   shearData.SplittingBarSpacing = SplittingBarSpacing;
   shearData.SplittingZoneLength = SplittingZoneLength;
   shearData.nSplittingBars      = nSplittingBars;

   shearData.ConfinementBarSize    = ConfinementBarSize;
   shearData.ConfinementBarSpacing = ConfinementBarSpacing;
   shearData.ConfinementZoneLength = ConfinementZoneLength;

   return shearData;
}




//////////////////////////////////////
//////////////////////////////////////
//////////////////////////////////////

CShearData2::CShearData2() :
   ShearBarType(WBFL::Materials::Rebar::Type::A615),
   ShearBarGrade(WBFL::Materials::Rebar::Grade::Grade60),
   bIsRoughenedSurface(true),
   bAreZonesSymmetrical(true),
   bUsePrimaryForSplitting(true),
   SplittingBarSize(WBFL::Materials::Rebar::Size::bsNone),
   SplittingBarSpacing(0),
   SplittingZoneLength(0),
   nSplittingBars(0),
   ConfinementBarSize(WBFL::Materials::Rebar::Size::bsNone),
   ConfinementBarSpacing(0),
   ConfinementZoneLength(0)
{
   // make sure we have at least one primary and horiz inter zone
   CShearZoneData2 tmp;
   tmp.ZoneNum = 0;
   tmp.ZoneLength = Float64_Max;
   ShearZones.push_back(tmp);

   CHorizontalInterfaceZoneData htmp;
   htmp.ZoneNum = 0;
   htmp.ZoneLength = Float64_Max;
   HorizontalInterfaceZones.push_back(htmp);
}

CShearData2::~CShearData2()
{
}

bool CShearData2::operator == (const CShearData2& rOther) const
{
   if (ShearZones != rOther.ShearZones)
   {
      return false;
   }

   if (bIsRoughenedSurface != rOther.bIsRoughenedSurface)
   {
      return false;
   }

   if (ShearBarGrade != rOther.ShearBarGrade)
   {
      return false;
   }

   if (ShearBarType != rOther.ShearBarType)
   {
      return false;
   }

   if (HorizontalInterfaceZones != rOther.HorizontalInterfaceZones)
   {
      return false;
   }

   if (bAreZonesSymmetrical != rOther.bAreZonesSymmetrical)
   {
      return false;
   }

   if (bUsePrimaryForSplitting != rOther.bUsePrimaryForSplitting)
   {
      return false;
   }

   if (SplittingBarSize != rOther.SplittingBarSize)
   {
      return false;
   }

   if (SplittingBarSpacing != rOther.SplittingBarSpacing)
   {
      return false;
   }

   if (SplittingZoneLength != rOther.SplittingZoneLength)
   {
      return false;
   }

   if (nSplittingBars != rOther.nSplittingBars)
   {
      return false;
   }

   if (ConfinementBarSize != rOther.ConfinementBarSize)
   {
      return false;
   }

   if (ConfinementBarSpacing != rOther.ConfinementBarSpacing)
   {
      return false;
   }

   if (ConfinementZoneLength != rOther.ConfinementZoneLength)
   {
      return false;
   }

   return true;
}

bool CShearData2::operator != (const CShearData2& rOther) const
{
   return !operator==(rOther);
}

HRESULT CShearData2::Load(WBFL::System::IStructuredLoad* pStrLoad)
{
   USES_CONVERSION;

   HRESULT hr = S_OK;

   pStrLoad->BeginUnit(_T("ShearData"));  // named this for historical reasons
   Float64 version = pStrLoad->GetVersion();

   if (5.0 <= version && version < 7)
   {
      std::_tstring strRebarMaterial;
      pStrLoad->Property(_T("RebarType"), &strRebarMaterial); // throw out old material string
   }

   // These were data members prior to version 8. Now they are needed for conversion
   WBFL::Materials::Rebar::Size legacy_ConfinementBarSize(WBFL::Materials::Rebar::Size::bsNone);
   Uint32         NumConfinementZones(0);
   bool           bDoStirrupsEngageDeck(true);
   WBFL::Materials::Rebar::Size TopFlangeBarSize(WBFL::Materials::Rebar::Size::bsNone);
   Float64        TopFlangeBarSpacing(0.0);

   if (version < 8)
   {
      if (version < 7)
      {
         legacy_ConfinementBarSize = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("ConfinementBarSize")).Size;
      }
      else
      {
         Uint32 key;
         pStrLoad->Property(_T("ConfinementBarSize"), &key);
         legacy_ConfinementBarSize = WBFL::Materials::Rebar::Size(key);
      }

      pStrLoad->Property(_T("ConfinementZone"), &NumConfinementZones);

      if (3.0 < version)
      {
         pStrLoad->Property(_T("DoStirrupsEngageDeck"), &bDoStirrupsEngageDeck);
      }
   }

   if (5.0 < version) // added in version 6.0
   {
      pStrLoad->Property(_T("IsRoughenedSurface"), &bIsRoughenedSurface);
   }

   if (version < 8)
   {
      if (version < 7)
      {
         if ( 2 < version ) // added in version 3
         {
            TopFlangeBarSize = WBFL::LRFD::RebarPool::ReadOldRebar(pStrLoad, _T("TopFlangeBarSize")).Size;
         }
      }
      else
      {
         Int32 key;
         pStrLoad->Property(_T("TopFlangeBarSize"), &key);
         TopFlangeBarSize = WBFL::Materials::Rebar::Size(key);
      }

      pStrLoad->Property(_T("TopFlangeBarSpacing"), &TopFlangeBarSpacing);
   }

   if (6 < version)
   {
      Int32 key;
      pStrLoad->Property(_T("ShearBarType"), &key);
      ShearBarType = WBFL::Materials::Rebar::Type(key);

      pStrLoad->Property(_T("ShearBarGrade"), &key);
      ShearBarGrade = WBFL::Materials::Rebar::Grade(key);
   }

   if (8 < version) // added in version 9
   {
      pStrLoad->Property(_T("AreZonesSymmetrical"), &bAreZonesSymmetrical);
      pStrLoad->Property(_T("UsePrimaryForSplitting"), &bUsePrimaryForSplitting);
   }

   bool bConvertToVersion9 = (version < 9);

   // Shear zones
   ShearZones.clear();

   ZoneIndexType nZones;
   if (!pStrLoad->Property(_T("ZoneCount"), &nZones))
   {
      return STRLOAD_E_INVALIDFORMAT;
   }

   for (ZoneIndexType zoneIdx = 0; zoneIdx < nZones; zoneIdx++)
   {
      CShearZoneData2 zd;
      hr = zd.Load(pStrLoad, bConvertToVersion9, legacy_ConfinementBarSize, NumConfinementZones, bDoStirrupsEngageDeck);
      if (FAILED(hr))
      {
         return hr;
      }

      ShearZones.push_back(zd);
   }

   std::sort(ShearZones.begin(), ShearZones.end(), ShearZoneData2Less());

   // there was a bug in the grid control that made the length of the last zone 0 when it should be Float64_Max
   // to represent "to mid-span" or "to end girder")
   if (0 < ShearZones.size())
   {
      if (IsEqual(ShearZones.back().ZoneLength, 0.0))
      {
         ShearZones.back().ZoneLength = Float64_Max;
      }

      // there was a bug that sometimes made the first zone begin at zone index 1
      // make sure the zone indexes are correct
      if (ShearZones.front().ZoneNum != 0)
      {
         ZoneIndexType zoneIdx = 0;
         for (auto& sd : ShearZones)
         {
            sd.ZoneNum = zoneIdx++;
         }
      }
   }

   if (bConvertToVersion9)
   {
      // Last thing is old "top flange" bars
      if (TopFlangeBarSize != WBFL::Materials::Rebar::Size::bsNone && TopFlangeBarSpacing > 0.0)
      {
         // should be an existing zone extended to mid-girder
         CHorizontalInterfaceZoneData& rzhdat = HorizontalInterfaceZones.front();
         rzhdat.BarSize = TopFlangeBarSize;
         rzhdat.BarSpacing = TopFlangeBarSpacing;
         rzhdat.nBars = 2; // this was hard-coded previously
      }
   }
   else // Stuff added in version 9 and after...
   {
      // Horizontal interface shear zones
      HorizontalInterfaceZones.clear();

      if (!pStrLoad->Property(_T("HorizZoneCount"), &nZones))
      {
         return STRLOAD_E_INVALIDFORMAT;
      }

      for (ZoneIndexType zoneIdx = 0; zoneIdx < nZones; zoneIdx++)
      {
         CHorizontalInterfaceZoneData zd;
         hr = zd.Load(pStrLoad);
         if (FAILED(hr))
         {
            return hr;
         }

         HorizontalInterfaceZones.push_back(zd);
      }

      std::sort(HorizontalInterfaceZones.begin(), HorizontalInterfaceZones.end(), HorizontalInterfaceZoneDataLess);

      // there was a bug in the grid control that made the length of the last zone 0 when it should be Float64_Max
      // to represent "to mid-span" or "to end girder")
      if (0 < HorizontalInterfaceZones.size())
      {
         if (IsEqual(HorizontalInterfaceZones.back().ZoneLength, 0.0))
         {
            HorizontalInterfaceZones.back().ZoneLength = Float64_Max;
         }

         // there was a bug that sometimes made the first zone begin at zone index 1
         // make sure the zone indexes are correct
         if (HorizontalInterfaceZones.front().ZoneNum != 0)
         {
            ZoneIndexType zoneIdx = 0;
            for (auto& zd : HorizontalInterfaceZones)
            {
               zd.ZoneNum = zoneIdx++;
            }
         }
      }

      Int32 key;
      pStrLoad->Property(_T("SplittingBarSize"), &key);
      SplittingBarSize = WBFL::Materials::Rebar::Size(key);

      pStrLoad->Property(_T("SplittingBarSpacing"), &SplittingBarSpacing);
      pStrLoad->Property(_T("SplittingZoneLength"), &SplittingZoneLength);
      pStrLoad->Property(_T("nSplittingBars"), &nSplittingBars);

      pStrLoad->Property(_T("ConfinementBarSize"), &key);
      ConfinementBarSize = WBFL::Materials::Rebar::Size(key);

      pStrLoad->Property(_T("ConfinementBarSpacing"), &ConfinementBarSpacing);
      pStrLoad->Property(_T("ConfinementZoneLength"), &ConfinementZoneLength);
   }

   pStrLoad->EndUnit();

   return hr;
}

HRESULT CShearData2::Save(WBFL::System::IStructuredSave* pStrSave)
{
   HRESULT hr = S_OK;


   pStrSave->BeginUnit(_T("ShearData"), 9.0);

   pStrSave->Property(_T("IsRoughenedSurface"), bIsRoughenedSurface);

   pStrSave->Property(_T("ShearBarType"), (Uint32)ShearBarType);
   pStrSave->Property(_T("ShearBarGrade"), (Uint32)ShearBarGrade);

   pStrSave->Property(_T("AreZonesSymmetrical"), bAreZonesSymmetrical);
   pStrSave->Property(_T("UsePrimaryForSplitting"), bUsePrimaryForSplitting);

   pStrSave->Property(_T("ZoneCount"), (Int32)ShearZones.size());

#if defined _DEBUG
   ZoneIndexType zoneIdx = 0;
#endif
   ShearZoneIterator i;
   for (i = ShearZones.begin(); i != ShearZones.end(); i++)
   {
      CShearZoneData2& pd = *i;
      ATLASSERT(pd.ZoneNum == zoneIdx++);
      hr = pd.Save(pStrSave);
      if (FAILED(hr))
      {
         return hr;
      }
   }

   pStrSave->Property(_T("HorizZoneCount"), (Int32)HorizontalInterfaceZones.size());

#if defined _DEBUG
   zoneIdx = 0;
#endif
   HorizontalInterfaceZoneIterator ih;
   for (ih = HorizontalInterfaceZones.begin(); ih != HorizontalInterfaceZones.end(); ih++)
   {
      CHorizontalInterfaceZoneData& rd = *ih;
      ATLASSERT(rd.ZoneNum == zoneIdx);
      hr = rd.Save(pStrSave);
      if (FAILED(hr))
      {
         return hr;
      }
   }

   pStrSave->Property(_T("SplittingBarSize"), (Uint32)SplittingBarSize);
   pStrSave->Property(_T("SplittingBarSpacing"), SplittingBarSpacing);
   pStrSave->Property(_T("SplittingZoneLength"), SplittingZoneLength);
   pStrSave->Property(_T("nSplittingBars"), nSplittingBars);

   pStrSave->Property(_T("ConfinementBarSize"), (Uint32)ConfinementBarSize);
   pStrSave->Property(_T("ConfinementBarSpacing"), ConfinementBarSpacing);
   pStrSave->Property(_T("ConfinementZoneLength"), ConfinementZoneLength);

   pStrSave->EndUnit();

   return S_OK;
}

void CShearData2::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;
   using WBFL::Materials::Rebar;

   // Zone lengths are entered in feet and spacings in inches, so the same length can differ in the last digits
   const Float64 tolerance = WBFL::Units::ConvertToSysUnits(0.0001, WBFL::Units::Measure::Feet);

   for (size_t i = 0; i < ShearZones.size(); i++)
   {
      const auto& zone = ShearZones[i];
      const ContextFields context{ {_T("zone"), i + 1}, {_T("length"), zone.ZoneLength}, {_T("spacing"), zone.BarSpacing} };
      const std::_tstring name = _T("shear zone ") + std::to_wstring(i + 1);
      const bool isLast = i + 1 == ShearZones.size(); // it goes to the end or the middle of the girder, so its length isn't used
      if (!isLast) RequirePositive(report, zone.ZoneLength, _T("PGS.Stirrups.ZoneLength"), _T("The length of ") + name, context);

      if (zone.VertBarSize != Rebar::Size::bsNone || zone.ConfinementBarSize != Rebar::Size::bsNone)
      {
         RequirePositive(report, zone.BarSpacing, _T("PGS.Stirrups.Spacing"), _T("The bar spacing in ") + name, context);
         if (!isLast && !::IsLE(zone.BarSpacing, zone.ZoneLength, tolerance))
         {
            report.AddError(_T("PGS.Stirrups.SpacingInZone"), _T("The bar spacing can't be more than the length of the zone in ") + name + _T("."), context);
         }
      }
   }

   // the bars at the ends of the girder
   auto checkEnd = [&](Rebar::Size size, Float64 spacing, Float64 length, LPCTSTR name)
   {
      if (size == Rebar::Size::bsNone) return;

      const ContextFields context{ {_T("length"), length}, {_T("spacing"), spacing} };
      RequireZeroOrMore(report, spacing, _T("PGS.Stirrups.EndZoneSpacing"), std::_tstring(_T("The bar spacing in the ")) + name, context);
      RequirePositive(report, length, _T("PGS.Stirrups.EndZoneLength"), std::_tstring(_T("The length of the ")) + name, context);
      if (IsPositive(length) && !::IsLE(spacing, length, tolerance))
      {
         report.AddError(_T("PGS.Stirrups.SpacingInEndZone"), std::_tstring(_T("The bar spacing can't be more than the length of the ")) + name + _T("."), context);
      }
   };
   checkEnd(SplittingBarSize, SplittingBarSpacing, SplittingZoneLength, _T("splitting zone"));
   checkEnd(ConfinementBarSize, ConfinementBarSpacing, ConfinementZoneLength, _T("confinement zone"));
   RequireZeroOrMore(report, nSplittingBars, _T("PGS.Stirrups.SplittingBars"), _T("The number of splitting bars"));
}

void CShearData2::CopyGirderEntryData(const GirderLibraryEntry* pGirderEntry)
{
   *this = pGirderEntry->GetShearData();
}