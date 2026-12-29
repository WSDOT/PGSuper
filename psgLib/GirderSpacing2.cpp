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
#include <WBFLTools/StructuredStorageShim.h>
#include <psgLib/GirderLabel.h>
#include <IFace\BeamFactory.h>
#include <format>
#include <PsgLib\GirderSpacing2.h>
#include <PsgLib\PierData2.h>
#include <PsgLib\TemporarySupportData.h>
#include <PsgLib\BridgeDescription2.h>
#include <psgLib\GirderLibraryEntry.h>
#include <WbflAtlExt.h>
#include <numeric>

/****************************************************************************
CLASS
   CGirderSpacingData2
****************************************************************************/

CGirderSpacingData2::CGirderSpacingData2()
{
   m_MeasurementType     = pgsTypes::NormalToItem;
   m_MeasurementLocation = pgsTypes::AtPierLine;
   
   m_RefGirderIdx = ALL_GIRDERS; // reference girder is the center of the girder group
   m_RefGirderOffsetType = pgsTypes::omtBridge;
   m_RefGirderOffset = 0;

   m_DefaultSpacing = WBFL::Units::ConvertToSysUnits(5.0,WBFL::Units::Measure::Feet);

   PGS_ASSERT_VALID;
}

CGirderSpacingData2::CGirderSpacingData2(const CGirderSpacingData2& rOther)
{
   MakeCopy(rOther);
}

CGirderSpacingData2::~CGirderSpacingData2()
{
}

CGirderSpacingData2& CGirderSpacingData2::operator= (const CGirderSpacingData2& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CGirderSpacingData2::operator == (const CGirderSpacingData2& rOther) const
{
   if ( m_MeasurementType != rOther.m_MeasurementType )
   {
      return false;
   }

   if ( m_MeasurementLocation != rOther.m_MeasurementLocation )
   {
      return false;
   }

   if ( m_RefGirderIdx != rOther.m_RefGirderIdx )
   {
      return false;
   }

   if ( m_RefGirderOffsetType != rOther.m_RefGirderOffsetType )
   {
      return false;
   }

   if ( !IsEqual(m_RefGirderOffset,rOther.m_RefGirderOffset) )
   {
      return false;
   }

   if ( m_GirderSpacing != rOther.m_GirderSpacing )
   {
      return false;
   }

   if ( m_SpacingGroups != rOther.m_SpacingGroups )
   {
      return false;
   }

   return true;
}

bool CGirderSpacingData2::operator != (const CGirderSpacingData2& rOther) const
{
   return !operator==(rOther);
}

HRESULT CGirderSpacingData2::Load(IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   USES_CONVERSION;

   CHRException hr;

   try
   {
      m_SpacingGroups.clear();
      m_GirderSpacing.clear();

      hr = pStrLoad->BeginUnit(_T("GirderSpacing"));

      Float64 version;
      hr = pStrLoad->get_Version(&version);


      CComVariant var;

      var.vt = VT_I4;
      hr = pStrLoad->get_Property(_T("MeasurementLocation"),&var);
      m_MeasurementLocation = (pgsTypes::MeasurementLocation)(var.lVal);

      if ( 1 < m_MeasurementLocation )
      {
         ATLASSERT(false); // bad data read from file... setting it to a default value
         m_MeasurementLocation = pgsTypes::AtPierLine;
      }

      var.vt = VT_I4;
      hr = pStrLoad->get_Property(_T("MeasurementType"),&var);
      m_MeasurementType = (pgsTypes::MeasurementType)(var.lVal);

      if ( 1 < m_MeasurementType )
      {
         ATLASSERT(false); // bad data read from file... setting it to a default value
         m_MeasurementType = pgsTypes::NormalToItem;
      }

      var.vt = VT_INDEX;
      hr = pStrLoad->get_Property(_T("RefGirder"),&var);
      m_RefGirderIdx = VARIANT2INDEX(var);

      var.vt = VT_I4;
      hr = pStrLoad->get_Property(_T("RefGirderOffsetType"),&var);
      m_RefGirderOffsetType = (pgsTypes::OffsetMeasurementType)(var.iVal);

      var.vt = VT_R8;
      hr = pStrLoad->get_Property(_T("RefGirderOffset"),&var);
      m_RefGirderOffset = var.dblVal;

      var.vt = VT_INDEX;
      hr = WBFL::Tools::ReadCount(pStrLoad, _T("SpacingGroupCount"), &var);

      GroupIndexType nGroups = VARIANT2INDEX(var);
      for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
      {
         hr = pStrLoad->BeginUnit(_T("SpacingGroup"));

         Float64 grp_version;
         hr = pStrLoad->get_Version(&grp_version);
         ATLASSERT(grp_version == 1);

         var.vt = VT_R8;
         hr = pStrLoad->get_Property(_T("Spacing"),&var);
         Float64 spacing = var.dblVal;

         var.vt = VT_INDEX;
         hr = pStrLoad->get_Property(_T("FirstGirderIndex"),&var);
         GirderIndexType firstGdrIdx = VARIANT2INDEX(var);

         hr = pStrLoad->get_Property(_T("LastGirderIndex"),&var);
         GirderIndexType lastGdrIdx = VARIANT2INDEX(var);

         for ( GirderIndexType gdrIdx = firstGdrIdx; gdrIdx < lastGdrIdx; gdrIdx++ )
         {
            m_GirderSpacing.push_back(spacing);
         }
         
         SpacingGroup group(firstGdrIdx,lastGdrIdx);
         m_SpacingGroups.push_back(group);


         hr = pStrLoad->EndUnit();
      }

      hr = pStrLoad->EndUnit();
   }
   catch (HRESULT)
   {
      ATLASSERT(false);
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }

   PGS_ASSERT_VALID;

   return hr;
}

HRESULT CGirderSpacingData2::Save(IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   PGS_ASSERT_VALID;

   HRESULT hr = S_OK;
   pStrSave->BeginUnit(_T("GirderSpacing"),1.0);

   pStrSave->put_Property(_T("MeasurementLocation"),CComVariant((long)m_MeasurementLocation));
   pStrSave->put_Property(_T("MeasurementType"),CComVariant((long)m_MeasurementType));

   // added in version 2
   pStrSave->put_Property(_T("RefGirder"),CComVariant(m_RefGirderIdx));
   pStrSave->put_Property(_T("RefGirderOffsetType"),CComVariant(m_RefGirderOffsetType));
   pStrSave->put_Property(_T("RefGirderOffset"),CComVariant(m_RefGirderOffset));

   pStrSave->put_Property(_T("SpacingGroupCount"),CComVariant((long)m_SpacingGroups.size()));

   std::vector<SpacingGroup>::iterator iter;
   for ( iter = m_SpacingGroups.begin(); iter != m_SpacingGroups.end(); iter++ )
   {
      SpacingGroup group = *iter;

      pStrSave->BeginUnit(_T("SpacingGroup"),1.0);

      pStrSave->put_Property(_T("Spacing"),CComVariant(m_GirderSpacing[group.first]));
      pStrSave->put_Property(_T("FirstGirderIndex"),CComVariant(group.first));
      pStrSave->put_Property(_T("LastGirderIndex"),CComVariant(group.second));

      pStrSave->EndUnit();
   }


   pStrSave->EndUnit();
   return hr;
}

void CGirderSpacingData2::MakeCopy(const CGirderSpacingData2& rOther)
{
   m_MeasurementType     = rOther.m_MeasurementType;
   m_MeasurementLocation = rOther.m_MeasurementLocation;

   m_RefGirderIdx        = rOther.m_RefGirderIdx;
   m_RefGirderOffset     = rOther.m_RefGirderOffset;
   m_RefGirderOffsetType = rOther.m_RefGirderOffsetType;

   m_GirderSpacing = rOther.m_GirderSpacing;
   m_SpacingGroups = rOther.m_SpacingGroups;

   m_DefaultSpacing = rOther.m_DefaultSpacing;

   PGS_ASSERT_VALID;
}

void CGirderSpacingData2::MakeAssignment(const CGirderSpacingData2& rOther)
{
   MakeCopy( rOther );
}

void CGirderSpacingData2::SetGirderSpacing(GroupIndexType grpIdx,Float64 s)
{
   GirderIndexType firstGdrIdx, lastGdrIdx;
   Float64 spacing;
   GetSpacingGroup(grpIdx,&firstGdrIdx,&lastGdrIdx,&spacing);

   SpacingIndexType firstSpaceIdx = firstGdrIdx;
   SpacingIndexType lastSpaceIdx  = lastGdrIdx-1;

   if ( m_GirderSpacing.size() <= lastSpaceIdx )
   {
      // the vector is too small... resize it so that everything fits
      m_GirderSpacing.resize(lastSpaceIdx+1);
   }

   _ASSERT( 0 <= firstSpaceIdx && firstSpaceIdx < (SpacingIndexType)m_GirderSpacing.size() );
   _ASSERT( 0 <= lastSpaceIdx  && lastSpaceIdx  < (SpacingIndexType)m_GirderSpacing.size() );
   for ( SpacingIndexType i = firstSpaceIdx; i <= lastSpaceIdx; i++ )
   {
      m_GirderSpacing[i] = s;
   }
   PGS_ASSERT_VALID;
}

void CGirderSpacingData2::SetMeasurementType(pgsTypes::MeasurementType mt)
{
   _ASSERT( mt == pgsTypes::AlongItem || mt == pgsTypes::NormalToItem );
   m_MeasurementType = mt;
   PGS_ASSERT_VALID;
}

pgsTypes::MeasurementType CGirderSpacingData2::GetMeasurementType() const
{
   return m_MeasurementType;
}

void CGirderSpacingData2::SetMeasurementLocation(pgsTypes::MeasurementLocation ml)
{
   _ASSERT( ml == pgsTypes::AtPierLine || ml == pgsTypes::AtCenterlineBearing );
   m_MeasurementLocation = ml;
   PGS_ASSERT_VALID;
}

pgsTypes::MeasurementLocation CGirderSpacingData2::GetMeasurementLocation() const
{
   return m_MeasurementLocation;
}

void CGirderSpacingData2::SetRefGirder(GirderIndexType refGdrIdx)
{
   m_RefGirderIdx = refGdrIdx;
}

GirderIndexType CGirderSpacingData2::GetRefGirder() const
{
   return m_RefGirderIdx;
}

void CGirderSpacingData2::SetRefGirderOffset(Float64 offset)
{
   m_RefGirderOffset = offset;
}

Float64 CGirderSpacingData2::GetRefGirderOffset() const
{
   return m_RefGirderOffset;
}

void CGirderSpacingData2::SetRefGirderOffsetType(pgsTypes::OffsetMeasurementType offsetDatum)
{
   m_RefGirderOffsetType = offsetDatum;
}

pgsTypes::OffsetMeasurementType CGirderSpacingData2::GetRefGirderOffsetType() const
{
   return m_RefGirderOffsetType;
}

GroupIndexType CGirderSpacingData2::GetSpacingGroupCount() const
{
   return m_SpacingGroups.size();
}

void CGirderSpacingData2::GetSpacingGroup(GroupIndexType groupIdx,GirderIndexType* pFirstGdrIdx,GirderIndexType* pLastGdrIdx,Float64* pSpacing) const
{
   _ASSERT( groupIdx < (SpacingIndexType)m_SpacingGroups.size() );
   SpacingGroup group = m_SpacingGroups[groupIdx];

   *pSpacing = m_GirderSpacing[group.first];
   *pFirstGdrIdx = group.first;
   *pLastGdrIdx  = group.second;

#if defined _DEBUG
   // make sure every spacing in the group has the value
   GirderIndexType firstGirderIdx = group.first;
   GirderIndexType lastGirderIdx  = group.second-1;
   for ( GirderIndexType i = firstGirderIdx + 1; i < lastGirderIdx; i++ )
   {
//      _ASSERT(IsEqual(*pSpacing,m_GirderSpacing[group.first]));
      _ASSERT(IsEqual(*pSpacing,m_GirderSpacing[i]));
   }
#endif
}

void CGirderSpacingData2::ExpandAll()
{
   m_SpacingGroups.clear();
   GirderIndexType nGirders = m_GirderSpacing.size();
   for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
   {
      m_SpacingGroups.push_back(SpacingGroup(gdrIdx,gdrIdx+1));
   }
}

void CGirderSpacingData2::Expand(GroupIndexType groupIdx)
{
   GirderIndexType firstGdrIdx, lastGdrIdx;
   Float64 spacing;
   GetSpacingGroup(groupIdx,&firstGdrIdx,&lastGdrIdx,&spacing);

   if ( (lastGdrIdx - firstGdrIdx) <= 1 )
   {
      return; // there is only one girder in the group...nothing to expand
   }

   std::vector<SpacingGroup>::iterator iter = m_SpacingGroups.begin() + groupIdx;
   std::vector<SpacingGroup>::iterator pos  = m_SpacingGroups.erase(iter); // returns the iterator the element after the one removed

   // inserted element goes before the iterator... insert returns position of newly inserted item
   // go in reverse order
   for ( GirderIndexType gdrIdx = lastGdrIdx; firstGdrIdx < gdrIdx; gdrIdx-- )
   {
      SpacingGroup group(gdrIdx-1,gdrIdx);
      pos = m_SpacingGroups.insert(pos,group);
   }
}

void CGirderSpacingData2::JoinAll(SpacingIndexType spacingKey)
{
   if ( m_GirderSpacing.size() == 0 )
   {
      return;
   }

   Float64 spacing = m_GirderSpacing[spacingKey];
   SpacingGroup firstGroup = m_SpacingGroups.front();
   SpacingGroup lastGroup  = m_SpacingGroups.back();

   SpacingGroup joinedGroup;
   joinedGroup.first  = firstGroup.first;
   joinedGroup.second = lastGroup.second;

   m_SpacingGroups.clear();
   m_SpacingGroups.push_back(joinedGroup);

   std::vector<Float64>::iterator iter;
   for ( iter = m_GirderSpacing.begin(); iter != m_GirderSpacing.end(); iter++ )
   {
      (*iter) = spacing;
   }
}

void CGirderSpacingData2::Join(GirderIndexType firstGdrIdx,GirderIndexType lastGdrIdx,SpacingIndexType spacingKey)
{
   _ASSERT(firstGdrIdx != lastGdrIdx);

   // girder index must be in the range
   _ASSERT( firstGdrIdx <= spacingKey && spacingKey <= lastGdrIdx );

   // get the girder spacing for the group
   Float64 spacing = m_GirderSpacing[spacingKey];

   // assign the spacing to the group
   SpacingIndexType firstSpaceIdx = SpacingIndexType(firstGdrIdx);
   SpacingIndexType nSpaces       = SpacingIndexType(lastGdrIdx - firstGdrIdx);
   for ( SpacingIndexType spaceIdx = firstSpaceIdx; spaceIdx < nSpaces; spaceIdx++ )
   {
      m_GirderSpacing[spaceIdx] = spacing;
   }

   // firstGdrIdx must match the "first" parameter of a SpacingGroup
   // lastGdrIdx  must match the "last"  parameter of a SpacingGroup
   // this is they way the UI grid works so we don't need to allow
   // for any more complicated joining than this.

   // create a local spacing groups container. It is easier to fill it up as we go
   // rather than manipulating the class data member... update the class data member
   // at the end of this function
   std::vector<SpacingGroup> spacingGroups;

   // loop until the first index in a group matches firstGdrIdx
   // save any group that comes before the first group
   std::vector<SpacingGroup>::iterator iter;
   for ( iter = m_SpacingGroups.begin(); iter != m_SpacingGroups.end(); iter++ )
   {
      SpacingGroup spacingGroup = *iter;
      if ( spacingGroup.first == firstGdrIdx )
      {
         break;
      }
      else
      {
         spacingGroups.push_back(spacingGroup);
      }
   }

   _ASSERT(iter != m_SpacingGroups.end()); // shouldn't have gone through the full vector

   // loop until the last index in a group matches lastGdrIdx
   // don't save any groups in the middle... these are the groups
   // being joined
   for ( ; iter != m_SpacingGroups.end(); iter++ )
   {
      SpacingGroup spacingGroup = *iter;
      if ( spacingGroup.second == lastGdrIdx )
      {
         iter++; // move iterator to next position because breaking out of the loop skips the increment operation
         break;
      }
   }

   // same the new group
   SpacingGroup newGroup(firstGdrIdx,lastGdrIdx);
   spacingGroups.push_back(newGroup);

   // copy the remaining groups
   if ( iter != m_SpacingGroups.end() )
   {
      spacingGroups.insert(spacingGroups.end(),iter,m_SpacingGroups.end());
   }

   // finally replace the data member with the local girder groups
   m_SpacingGroups = spacingGroups;
}

SpacingIndexType CGirderSpacingData2::GetSpacingCount() const
{
   return m_GirderSpacing.size();
}

Float64 CGirderSpacingData2::GetGirderSpacing(SpacingIndexType spacingIdx) const
{
   if ( m_GirderSpacing.size() == 0 )
   {
      return 0;
   }
   else
   {
      _ASSERT( 0 <= spacingIdx && spacingIdx < (SpacingIndexType)m_GirderSpacing.size() );
      return m_GirderSpacing[spacingIdx];
   }
}

GroupIndexType CGirderSpacingData2::GetSpacingGroupIndex(GirderIndexType gdrIdx) const
{
   // returns the spacing group that a girder belongs to
   GroupIndexType spacingGroupIdx = 0;
   for (const auto& group : m_SpacingGroups)
   {
      if (group.first <= gdrIdx && gdrIdx <= group.second)
      {
         return spacingGroupIdx;
      }
      spacingGroupIdx++;
   }

   ATLASSERT(false); // girder was not found
   return INVALID_INDEX;
}

void CGirderSpacingData2::InitGirderCount(GirderIndexType nGirders)
{
   m_SpacingGroups.clear();
   m_GirderSpacing.clear();

   if (1 < nGirders)
   {
      SpacingGroup group;
      group.first = 0;
      group.second = nGirders - 1;

      m_SpacingGroups.push_back(group);

      m_GirderSpacing.insert(m_GirderSpacing.end(), nGirders - 1, m_DefaultSpacing);
   }
}

void CGirderSpacingData2::AddGirders(GirderIndexType nGirdersToAdd)
{
   if (nGirdersToAdd == 0) return;

   if ( m_GirderSpacing.size() == 0 )
   {
      SpacingGroup group;
      group.first = 0;
      group.second = nGirdersToAdd -1;

      m_SpacingGroups.push_back(group);

      SpacingIndexType nSpaces = nGirdersToAdd -1; // there is one fewer spaces then girders
      m_GirderSpacing.insert(m_GirderSpacing.end(),nSpaces,m_DefaultSpacing);
   }
   else
   {
      SpacingIndexType nSpaces = nGirdersToAdd; // adding the same number of spaces as girders
      Float64 spacing = m_GirderSpacing.back();
      m_GirderSpacing.insert(m_GirderSpacing.end(),nSpaces, spacing );

      SpacingGroup& group = m_SpacingGroups.back();
      group.second += nGirdersToAdd;
   }
}

void CGirderSpacingData2::RemoveGirders(GirderIndexType nGirdersToRemove)
{
   if (nGirdersToRemove == 0) return;

   _ASSERT( nGirdersToRemove <= (GirderIndexType)(m_GirderSpacing.size()+1) ); // trying to remove too many girders

   Float64 default_spacing = m_GirderSpacing.front(); // hang onto this spacing before we change the size of the vector

   SpacingIndexType nSpacesToRemove = nGirdersToRemove;
   for (SpacingIndexType i = 0; i < nSpacesToRemove; i++)
   {
      m_GirderSpacing.pop_back();
   }

   GirderIndexType nGirders = m_GirderSpacing.size() + 1;

   // fix up the girder groups
   if ( nGirders == 1 )
   {
      // if there is only one girder left, then there is no spacing
      m_DefaultSpacing = default_spacing; // the default spacing, if girders are added back, is the last spacing used before nGirders when to 1
      m_GirderSpacing.clear();
      m_SpacingGroups.clear();
   }
   else
   {
      std::vector<SpacingGroup>::iterator iter(m_SpacingGroups.begin());
      std::vector<SpacingGroup>::iterator end(m_SpacingGroups.end());
      GirderIndexType gdrCount = 0;
      for ( ; iter != end; iter++ )
      {
         SpacingGroup& group = *iter;

         if ( nGirders-1 <= group.second )
         {
            // the current group goes beyond the number of girders..
            group.second = nGirders-1;
            iter++;
            break;
         }
      }

      m_SpacingGroups.erase(iter,m_SpacingGroups.end());
   }
}

void CGirderSpacingData2::SetGirderCount(GirderIndexType nGirders)
{
   if ( m_GirderSpacing.size() == 0 && nGirders == 1 )
   {
      return;
   }

   if ( m_GirderSpacing.size() == 0 )
   {
      AddGirders(nGirders);
   }
   else
   {
      if ( nGirders < m_GirderSpacing.size()+1 )
      {
         RemoveGirders(m_GirderSpacing.size() + 1 - nGirders);
      }
      else
      {
         AddGirders(nGirders - (m_GirderSpacing.size()+1));
      }
   }
}

#if defined _DEBUG
void CGirderSpacingData2::AssertValid() const
{
   ATLASSERT( m_MeasurementType     == pgsTypes::AlongItem  || m_MeasurementType     == pgsTypes::NormalToItem );
   ATLASSERT( m_MeasurementLocation == pgsTypes::AtPierLine || m_MeasurementLocation == pgsTypes::AtCenterlineBearing );
}
#endif


/****************************************************************************
CLASS
   CGirderSpacing2
****************************************************************************/
CGirderSpacing2::CGirderSpacing2()
{
   m_pPier = nullptr;
   m_pTempSupport = nullptr;
}

CGirderSpacing2::CGirderSpacing2(const CGirderSpacing2& rOther)
{
   m_pPier = nullptr;
   m_pTempSupport = nullptr;
   MakeCopy(rOther);
}

CGirderSpacing2::CGirderSpacing2(const CGirderSpacingData2& rOther)
{
   m_pPier = nullptr;
   m_pTempSupport = nullptr;
   CGirderSpacingData2::MakeCopy(rOther);
}

CGirderSpacing2::~CGirderSpacing2()
{
}


CGirderSpacing2& CGirderSpacing2::operator= (const CGirderSpacing2& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

void CGirderSpacing2::SetPier(const CPierData2* pPier)
{
   m_pPier = pPier;
   m_pTempSupport = nullptr;
}

const CPierData2* CGirderSpacing2::GetPier() const
{
   return m_pPier;
}

void CGirderSpacing2::SetTemporarySupport(const CTemporarySupportData* pTS)
{
   m_pTempSupport = pTS;
   m_pPier = nullptr;
}

const CTemporarySupportData* CGirderSpacing2::GetTemporarySupport() const
{
   return m_pTempSupport;
}

pgsTypes::MeasurementType CGirderSpacing2::GetMeasurementType() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( m_pTempSupport == nullptr && pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetMeasurementType();
   }
   else
   {
      return CGirderSpacingData2::GetMeasurementType();
   }
}

pgsTypes::MeasurementLocation CGirderSpacing2::GetMeasurementLocation() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( m_pTempSupport == nullptr && pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetMeasurementLocation();
   }
   else
   {
      return CGirderSpacingData2::GetMeasurementLocation();
   }
}

GirderIndexType CGirderSpacing2::GetRefGirder() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetRefGirder();
   }
   else
   {
      return CGirderSpacingData2::GetRefGirder();
   }
}

Float64 CGirderSpacing2::GetRefGirderOffset() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetRefGirderOffset();
   }
   else
   {
      return CGirderSpacingData2::GetRefGirderOffset();
   }
}

pgsTypes::OffsetMeasurementType CGirderSpacing2::GetRefGirderOffsetType() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetRefGirderOffsetType();
   }
   else
   {
      return CGirderSpacingData2::GetRefGirderOffsetType();
   }
}

void CGirderSpacing2::SetGirderSpacing(GroupIndexType spacingGroupIdx,Float64 s)
{
   if ( 1 < GetGirderCount() )
   {
      CGirderSpacingData2::SetGirderSpacing(spacingGroupIdx,s);
   }
}

GroupIndexType CGirderSpacing2::GetSpacingGroupCount() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      if ( pBridgeDesc->UseSameNumberOfGirdersInAllGroups() )
      {
         return 1;
      }
      else
      {
         return CGirderSpacingData2::GetSpacingGroupCount();
      }
   }
   else
   {
      return CGirderSpacingData2::GetSpacingGroupCount();
   }
}

void CGirderSpacing2::GetSpacingGroup(GroupIndexType spacingGroupIdx,GirderIndexType* pFirstGdrIdx,GirderIndexType* pLastGdrIdx,Float64* pSpacing) const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      // this spacing object is attached to a bridge model
      // the spacing is defined at the bridge model level (one spacing used everywhere)
      *pSpacing = pBridgeDesc->GetGirderSpacing();
      *pFirstGdrIdx = 0;

      if ( pBridgeDesc->UseSameNumberOfGirdersInAllGroups() )
      {
         // the same number of girders is used in all groups so the last girder
         // in this spacing group is the nGirders-1 from the bridge level
         *pLastGdrIdx = pBridgeDesc->GetGirderCount()-1;
      }
      else
      {
         // a different number of girders is used in each group.
         // the last girder in this group comes from the spacing group
         const SpacingGroup& group = m_SpacingGroups[spacingGroupIdx];
         *pLastGdrIdx  = group.second;
      }
   }
   else
   {
      _ASSERT( spacingGroupIdx < (SpacingIndexType)m_SpacingGroups.size() );
      const SpacingGroup& group = m_SpacingGroups[spacingGroupIdx];

      *pSpacing = m_GirderSpacing[group.first];
      *pFirstGdrIdx = group.first;
      *pLastGdrIdx  = group.second;

#if defined _DEBUG
      // make sure every spacing in the group has the value
      GirderIndexType firstGirderIdx = group.first;
      GirderIndexType lastGirderIdx  = group.second-1;
      for ( GirderIndexType i = firstGirderIdx + 1; i < lastGirderIdx; i++ )
      {
   //      _ASSERT(IsEqual(*pSpacing,m_GirderSpacing[group.first]));
         _ASSERT(IsEqual(*pSpacing,m_GirderSpacing[i]));
      }
#endif
   }
}

GirderIndexType CGirderSpacing2::GetGirderCount() const
{
   return GetSpacingCount()+1;
}

SpacingIndexType CGirderSpacing2::GetSpacingCount() const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      // this spacing object is connected to a bridge and the spacing type is for the whole bridge
      if ( pBridgeDesc->UseSameNumberOfGirdersInAllGroups() )
      {
         // using the same number of girders in all spans
         return pBridgeDesc->GetGirderCount()-1;
      }
      else
      {
         // using a different number of girders in each group
         const CGirderGroupData* pGroup;
         if ( m_pPier )
         {
            // this spacing is measured at a pier
            if ( m_pPier->GetGirderSpacing(pgsTypes::Back) == this )
            {
               // this spacing is for the back side of this pier
               // get the girder group for the span on the back side of this pier
               pGroup = pBridgeDesc->GetGirderGroup(m_pPier->GetSpan(pgsTypes::Back));
            }
            else
            {
               // this spacing is for the ahead side of this pier
               // get the girder group for the span on the ahead side of this pier
               pGroup = pBridgeDesc->GetGirderGroup(m_pPier->GetSpan(pgsTypes::Ahead));
            }
         }
         else if ( m_pTempSupport )
         {
            // this spacing is measured at a temporary support
            pGroup = pBridgeDesc->GetGirderGroup(m_pTempSupport->GetSpan());
         }

         if ( pGroup == nullptr )
         {
            return CGirderSpacingData2::GetSpacingCount();
         }

         // get the number of girders in the group and compute the number of spaces
         GirderIndexType nGirders = pGroup->GetGirderCount();
         SpacingIndexType nSpaces = nGirders-1;
         return nSpaces;
      }
   }
   else
   {
      if ( pBridgeDesc && pBridgeDesc->UseSameNumberOfGirdersInAllGroups() )
      {
         // using the same number of girders in all spans
         return pBridgeDesc->GetGirderCount()-1;
      }

      return CGirderSpacingData2::GetSpacingCount();
   }
}

Float64 CGirderSpacing2::GetGirderSpacing(SpacingIndexType spacingIdx) const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( pBridgeDesc && IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      return pBridgeDesc->GetGirderSpacing();
   }
   else
   {
      return CGirderSpacingData2::GetGirderSpacing(spacingIdx);
   }
}

void CGirderSpacing2::MakeCopy(const CGirderSpacing2& rOther)
{
   CGirderSpacingData2::MakeCopy(rOther);
   m_pPier = rOther.m_pPier;
   m_pTempSupport = rOther.m_pTempSupport;
}

void CGirderSpacing2::MakeAssignment(const CGirderSpacing2& rOther)
{
   MakeCopy(rOther);
}

const CBridgeDescription2* CGirderSpacing2::GetBridgeDescription() const
{
   if ( m_pPier )
   {
      return m_pPier->GetBridgeDescription();
   }

   if ( m_pTempSupport && m_pTempSupport->GetSpan() )
   {
      return m_pTempSupport->GetSpan()->GetBridgeDescription();
   }

   return nullptr;
}

Float64 CGirderSpacing2::GetSpacingWidth(Float64 skew) const
{
   const CGirderGroupData* pGroup = GetGirderGroup();
   GirderIndexType nGirders = GetGirderCount();
   return GetSpacingWidthToGirder(nGirders - 1, skew);
}

std::pair<Float64, Float64> CGirderSpacing2::GetAllowableSpacing(GroupIndexType spacingGroupIdx, Float64 skew) const
{
   const auto* pBridge = GetBridgeDescription();
   const auto* pGroup = GetGirderGroup();
   const auto spacingType = pBridge->GetGirderSpacingType();
   const auto deckType = pBridge->GetDeckDescription()->GetDeckType();

   // the range of a girder is normal to it
   const auto skewCorrection = GetMeasurementType() == pgsTypes::NormalToItem ? 1.0 : fabs(1 / cos(skew));

   GirderIndexType firstGdrIdx, lastGdrIdx;
   Float64 spacing;
   GetSpacingGroup(spacingGroupIdx, &firstGdrIdx, &lastGdrIdx, &spacing);

   Float64 minSpacing = -MAX_GIRDER_SPACING;
   Float64 maxSpacing = MAX_GIRDER_SPACING;
   for (GirderIndexType gdrIdx = firstGdrIdx; gdrIdx < lastGdrIdx; gdrIdx++)
   {
      // half of a space belongs to each of its girders
      Float64 minSum = 0, maxSum = 0;
      for (auto idx : { gdrIdx, gdrIdx + 1 })
      {
         const auto* pEntry = pGroup->GetGirder(idx)->GetGirderLibraryEntry();
         if (pEntry == nullptr) return { -MAX_GIRDER_SPACING, MAX_GIRDER_SPACING }; // the file has a girder that isn't in its library, which is a problem of its own

         // What the spacing is depends on the spacing type, and the range of the girder is for the same thing:
         // - spread beams: the distance between the girders. The least is the width of the girder.
         // - adjacent beams, such as box beams: the width of the joint between them, from 0 to the largest joint of the girder.
         // - adjacent beams without joints (sbsConstantAdjacent), such as deck bulb tees: the distance between the girders, which gives the
         //   width of the top flange. The range is the one of the top flange.
         const auto pFactory = pEntry->GetBeamFactory();
         Float64 minimum, maximum;
         if (pFactory->IsSupportedDeckType(deckType, spacingType))
         {
            pFactory->GetAllowableSpacingRange(pEntry->GetDimensions(), deckType, spacingType, &minimum, &maximum);
         }
         else
         {
            // Old files can have a deck that doesn't go with the spacing type, such as an overlay on box beams with a uniform spacing. The girder
            // has no range for that (it returns 0 to 0), but the girders still can't overlap.
            minimum = IsJointSpacing(spacingType) ? 0.0 : pFactory->GetBeamWidth(pEntry->GetDimensions(), pgsTypes::metStart);
            maximum = MAX_GIRDER_SPACING;
         }
         minSum += minimum;
         maxSum += maximum;
      }
      minSpacing = Max(minSpacing, skewCorrection * minSum / 2);
      maxSpacing = Min(maxSpacing, skewCorrection * maxSum / 2);
   }
   return { minSpacing, maxSpacing };
}

void CGirderSpacing2::Validate(WBFL::System::ValidationReport& report) const
{
   // The skew angle comes from the alignment, which is not part of this data. Skew makes the limits along a pier larger, so without it only
   // the lower limit normal to the girders is certain there. The spacing grid of the dialogs knows the skew and checks both limits.
   const bool isAlongItem = GetMeasurementType() == pgsTypes::AlongItem;

   const bool isJoint = IsJointSpacing(GetBridgeDescription()->GetGirderSpacingType());
   for (GroupIndexType grpIdx = 0; grpIdx < GetSpacingGroupCount(); grpIdx++)
   {
      GirderIndexType firstGdrIdx, lastGdrIdx;
      Float64 spacing;
      GetSpacingGroup(grpIdx, &firstGdrIdx, &lastGdrIdx, &spacing);

      auto [minSpacing, maxSpacing] = GetAllowableSpacing(grpIdx, 0.0);
      if (isAlongItem)
      {
         if (minSpacing < 0) minSpacing = -MAX_GIRDER_SPACING;
         maxSpacing = MAX_GIRDER_SPACING;
      }

      if (!::InRange(minSpacing, spacing, maxSpacing, 0.001)) // a millimeter, as in the spacing grid
      {
         report.AddError(isJoint ? _T("PGS.Spacing.Joint") : _T("PGS.Spacing.Girder"),
            std::format(_T("The {} spacing between Girders {} and {} is out of range."), isJoint ? _T("joint") : _T("girder"), LABEL_GIRDER(firstGdrIdx), LABEL_GIRDER(lastGdrIdx)),
            { {_T("spacing"), spacing}, {_T("minimum"), minSpacing}, {_T("maximum"), maxSpacing} });
      }
   }
}

Float64 CGirderSpacing2::GetSpacingWidthToGirder(GirderIndexType targetGirderIdx,Float64 skew) const
{
   const CBridgeDescription2* pBridgeDesc = GetBridgeDescription();
   if ( ::IsJointSpacing(pBridgeDesc->GetGirderSpacingType()) )
   {
      Float64 total_width = 0;
      const CGirderGroupData* pGroup = GetGirderGroup();

      for ( GirderIndexType gdrIdx = 0; gdrIdx <= targetGirderIdx; gdrIdx++ )
      {
         const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);

         // we want the width of the girder on the left and right side of the
         // girder line. for asymmetric girders, these may not be the same.
         // think of a left exterior decked girders defined by its top width with 
         // the flange on the left side of the web begin longer than the flange on
         // the right side of the web. the web line is the girder "centerline".
         // (girder width)/2 doesn't guarantee we have the centerline location
         // relative to the left edge of the girder top flange
         Float64 wLeft, wRight;
         GetGirderWidth(pGirder,&wLeft,&wRight);
         Float64 width;
         if (gdrIdx == 0)
         {
            width = wRight;
         }
         else if (gdrIdx == targetGirderIdx)
         {
            width = wLeft;
         }
         else
         {
            width = wLeft + wRight;
         }

         if (GetMeasurementType() == pgsTypes::AlongItem)
         {
            // joint spacing is measured along the skew line, but girder spacing is always normal to the girder
            // adjust width by skew
            width /= cos(skew);
         }

         Float64 joint_width = 0;
         if ( gdrIdx != targetGirderIdx)
         {
            joint_width = m_GirderSpacing[gdrIdx];
         }

         total_width += width + joint_width;
      }

      return total_width;
   }
   else
   {
      auto end = targetGirderIdx < m_GirderSpacing.size() ? m_GirderSpacing.begin() + targetGirderIdx : m_GirderSpacing.end();
      return std::accumulate(m_GirderSpacing.begin(),end,0.0);
   }
}

const CGirderGroupData* CGirderSpacing2::GetGirderGroup() const
{
   const CSpanData2* pSpan;
   if ( m_pPier )
   {
      if ( m_pPier->GetGirderSpacing(pgsTypes::Back) == this )
      {
         pSpan = m_pPier->GetPrevSpan();
      }
      else
      {
         pSpan = m_pPier->GetNextSpan();
      }
   }
   else if ( m_pTempSupport )
   {
      pSpan = m_pTempSupport->GetSpan();
   }
   else
   {
      // spacing data is not hooked up to a bridge model
      return nullptr;
   }

   const CGirderGroupData* pGroup = GetBridgeDescription()->GetGirderGroup(pSpan);
   return pGroup;
}

void CGirderSpacing2::GetGirderWidth(const CSplicedGirderData* pGirder, Float64* pLeft, Float64* pRight) const
{
   if (IsTopWidthSpacing(pGirder->GetGirderGroup()->GetBridgeDescription()->GetGirderSpacingType()))
   {
      pgsTypes::MemberEndType endType;
      if (m_pPier && m_pPier->HasSpacing())
      {
         endType = (m_pPier->GetGirderSpacing(pgsTypes::Ahead) == this) ? pgsTypes::metStart : pgsTypes::metEnd;
      }
      else
      {
         endType = pgsTypes::metStart;
      }
      pGirder->GetTopWidth(endType,pLeft,pRight);
   }
   else
   {
      const GirderLibraryEntry* pLibEntry = pGirder->GetGirderLibraryEntry();
      Float64 w = pLibEntry->GetBeamWidth(pgsTypes::metStart);
      *pLeft = w / 2;
      *pRight = *pLeft;
   }
}

#if defined _DEBUG
void CGirderSpacing2::AssertValid() const
{
   CGirderSpacingData2::AssertValid();

   const CGirderGroupData* pGroup = GetGirderGroup();
   if ( pGroup )
   {
      GirderIndexType nGirders = pGroup->m_Girders.size();
      bool bIsSpacingHere = false;
      if ( m_pPier )
      {
         bIsSpacingHere = m_pPier->HasSpacing();
      }
      else
      {
         bIsSpacingHere = m_pTempSupport->HasSpacing();
      }

      if ( bIsSpacingHere )
      {
         ATLASSERT(nGirders == m_GirderSpacing.size() + 1);
         if (1 < nGirders)
         {
            ATLASSERT(m_SpacingGroups.front().first == 0);
            ATLASSERT(m_SpacingGroups.back().second == nGirders - 1);
         }
         else
         {
            ATLASSERT(m_SpacingGroups.empty());
            ATLASSERT(m_SpacingGroups.empty());
         }
      }
   }
}
#endif
