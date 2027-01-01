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
#include <PsgLib\StrandData.h>
#include <psgLib/GirderLibraryEntry.h>
#include <LRFD\StrandPool.h>
#include <System\Flags.h>

void CDirectStrandFillInfo::Load(WBFL::System::IStructuredLoad* pStrLoad)
{
   try
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("DirectStrandFillInfo"));


      permStrandGridIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("idxStrandGrid"));

      numFilled = WBFL::System::Read<IndexType>(pStrLoad, _T("numFilled"));

      pStrLoad->EndUnit();
   }
   catch(...)
   {
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }
}

void CDirectStrandFillInfo::Save(WBFL::System::IStructuredSave* pStrSave) const
{
   pStrSave->BeginUnit(_T("DirectStrandFillInfo"),1.0);
   pStrSave->Property(_T("idxStrandGrid"), permStrandGridIdx);
   pStrSave->Property(_T("numFilled"), numFilled);
   pStrSave->EndUnit();
}

bool CDirectStrandFillInfo::operator==(const CDirectStrandFillInfo& rOther) const
{
   if ( permStrandGridIdx != rOther.permStrandGridIdx )
   {
      return false;
   }

   if ( numFilled != rOther.numFilled )
   {
      return false;
   }

   return true;
}

bool CDirectStrandFillInfo::operator!=(const CDirectStrandFillInfo& rOther) const
{
   return !CDirectStrandFillInfo::operator==(rOther);
}

StrandIndexType CDirectStrandFillCollection::GetFilledStrandCount() const
{
   StrandIndexType cnt(0);

   const_iterator it    = begin();
   const_iterator itend = end();
   while(it!=itend)
   {
      cnt += it->numFilled;
      it++;
   }

   return cnt;
}

bool CDirectStrandFillCollection::IsStrandFilled(GridIndexType indexGrid) const
{
   return 0 < GetFillCountAtIndex(indexGrid) ? true : false;
}

StrandIndexType CDirectStrandFillCollection::GetFillCountAtIndex(GridIndexType indexGrid) const
{
   const_iterator it    = begin();
   const_iterator itend = end();
   while(it!=itend)
   {
      if (it->permStrandGridIdx == indexGrid)
      {
         return it->numFilled;
      }

      it++;
   }

   return 0;
}

void CDirectStrandFillCollection::RemoveFill(GridIndexType idxGrid) 
{
   std::vector<CDirectStrandFillInfo>::iterator it = m_StrandFill.begin();
   std::vector<CDirectStrandFillInfo>::iterator itend = m_StrandFill.end();
   while(it!=itend)
   {
      if (it->permStrandGridIdx == idxGrid)
      {
         m_StrandFill.erase(it);
         return;
      }
      it++;
   }

   ATLASSERT(false); // not found?
}

void CDirectStrandFillCollection::AddFill(const CDirectStrandFillInfo& fillInf)
{
   ATLASSERT(fillInf.numFilled>0); // compressed container should not contain unfilled strands

   StrandIndexType localIdx = fillInf.permStrandGridIdx;

   // Fill in sorted order
   CDirectStrandFillCollection::const_iterator it = m_StrandFill.begin();
   CDirectStrandFillCollection::const_iterator itend = m_StrandFill.end();
   while(it!=itend)
   {
      ATLASSERT(it->permStrandGridIdx!=localIdx); // should never have duplicates
      if (it->permStrandGridIdx > localIdx)
      {
         m_StrandFill.insert(it, fillInf);
         return;
      }
      it++;
   }

   m_StrandFill.push_back(fillInf);
}

const CDirectStrandFillInfo& CDirectStrandFillCollection::GetFill(IndexType fillNo) const
{
   ATLASSERT(fillNo < m_StrandFill.size());
   return m_StrandFill[fillNo];
}

/////////////////////////////////////////////////////////////////////////////////////
std::array<std::vector<Float64>, 4> CStrandRow::ms_oldHarpPoints;

CStrandRow::CStrandRow()
{
   m_Z = WBFL::Units::ConvertToSysUnits(2.0,WBFL::Units::Measure::Inch);
   m_Spacing = m_Z;
   m_StrandType = pgsTypes::Straight;
   m_nStrands = 0;

   for ( int i = 0; i < 4; i++ )
   {
      m_Y[i]    = WBFL::Units::ConvertToSysUnits(2.0,WBFL::Units::Measure::Inch);
      m_Face[i] = pgsTypes::BottomFace;
   }

   m_bIsExtendedStrand[pgsTypes::metStart] = false;
   m_bIsExtendedStrand[pgsTypes::metEnd] = false;

   m_bIsDebonded[pgsTypes::metStart] = false;
   m_bIsDebonded[pgsTypes::metEnd] = false;
   m_DebondLength[pgsTypes::metStart] = 0;
   m_DebondLength[pgsTypes::metEnd] = 0;
}

bool CStrandRow::operator==(const CStrandRow& other) const
{
   if ( !IsEqual(m_Z,other.m_Z) )
   {
      return false;
   }

   if ( !IsEqual(m_Spacing,other.m_Spacing) )
   {
      return false;
   }

   if ( m_StrandType != other.m_StrandType )
   {
      return false;
   }

   if ( m_nStrands != other.m_nStrands )
   {
      return false;
   }

   for ( int i = 0; i < 4; i++ )
   {
      if ( !IsEqual(m_Y[i],other.m_Y[i]) )
      {
         return false;
      }

      if ( m_Face[i] != other.m_Face[i] )
      {
         return false;
      }
   }

   if ( m_StrandType != pgsTypes::Temporary )
   {
      for ( int i = 0; i < 2; i++ )
      {
         pgsTypes::MemberEndType end = (pgsTypes::MemberEndType)i;

         if ( m_bIsExtendedStrand[end] != other.m_bIsExtendedStrand[end] )
         {
            return false;
         }

         if ( m_bIsDebonded[end] )
         {
            if ( m_bIsDebonded[end] != other.m_bIsDebonded[end] )
            {
               return false;
            }

            if ( !IsEqual(m_DebondLength[end],other.m_DebondLength[end]) )
            {
               return false;
            }
         }
      }
   }

   return true;
}

bool CStrandRow::operator!=(const CStrandRow& other) const
{
   return !operator==(other);
}

bool CStrandRow::operator<(const CStrandRow& other) const
{
   return (m_StrandType < other.m_StrandType ? true : false);
}

void CStrandRow::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("StrandRow"),4.0);

   pStrSave->Property(_T("InnerSpacing"), m_Z);
   pStrSave->Property(_T("Spacing"), m_Spacing);
   
   // added in version 2
   LPCTSTR strStrandType[3]={_T("Straight"),_T("Harped"),_T("Temporary")};
   pStrSave->Property(_T("Type"), strStrandType[m_StrandType]);

   pStrSave->Property(_T("NStrands"), m_nStrands);

   //pStrSave->Property(_T("XStart"), m_X[ZoneBreakType::Start]); // added in version 3 (removed in version 4)
   pStrSave->Property(_T("YStart"), m_Y[ZoneBreakType::Start]);
   pStrSave->Property(_T("FaceStart"), m_Face[ZoneBreakType::Start] == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));

   // added in version 2
   //pStrSave->Property(_T("XLHP"), m_X[ZoneBreakType::LeftBreak]); (removed in version 4)
   pStrSave->Property(_T("YLHP"), m_Y[ZoneBreakType::LeftBreak]);
   pStrSave->Property(_T("FaceLHP"), m_Face[ZoneBreakType::LeftBreak] == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));

   // added in version 2
   // pStrSave->Property(_T("XRHP"), m_X[ZoneBreakType::RightBreak]); (removed in version 4)
   pStrSave->Property(_T("YRHP"), m_Y[ZoneBreakType::RightBreak]);
   pStrSave->Property(_T("FaceRHP"), m_Face[ZoneBreakType::RightBreak] == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));

   // pStrSave->Property(_T("XEnd"), m_X[ZoneBreakType::End]); // added in version 3 (removed in vesrion 4)
   pStrSave->Property(_T("YEnd"), m_Y[ZoneBreakType::End]);
   pStrSave->Property(_T("FaceEnd"), m_Face[ZoneBreakType::End] == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));

   //pStrSave->Property(_T("IsTemporaryStrand"), m_bIsTemporaryStrand); // removed in version 2

   pStrSave->Property(_T("IsExtendedStrandStart"), m_bIsExtendedStrand[pgsTypes::metStart]);
   pStrSave->Property(_T("IsExtendedStrandEnd"), m_bIsExtendedStrand[pgsTypes::metEnd]);
   pStrSave->Property(_T("IsDebondedStart"), m_bIsDebonded[pgsTypes::metStart]);
   pStrSave->Property(_T("IsDebondedEnd"), m_bIsDebonded[pgsTypes::metEnd]);
   pStrSave->Property(_T("DebondLengthStart"), m_DebondLength[pgsTypes::metStart]);
   pStrSave->Property(_T("DebondLengthEnd"), m_DebondLength[pgsTypes::metEnd]);

   pStrSave->EndUnit();
}

void CStrandRow::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   try
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("StrandRow"));

      Float64 version = pStrLoad->GetVersion();

      m_Z = WBFL::System::Read<Float64>(pStrLoad, _T("InnerSpacing"));

      m_Spacing = WBFL::System::Read<Float64>(pStrLoad, _T("Spacing"));

      // added in version 2
      if ( 1.0 < version )
      {
         const auto typeValue = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type"));
         if ( typeValue == _T("Straight") )
         {
            m_StrandType = pgsTypes::Straight;
         }
         else if ( typeValue == _T("Harped") )
         {
            m_StrandType = pgsTypes::Harped;
         }
         else
         {
            m_StrandType = pgsTypes::Temporary;
         }
      }

      m_nStrands = WBFL::System::Read<IndexType>(pStrLoad, _T("NStrands"));

      if ( 2 < version && version < 4 )
      {
         // added in version 3
         // removed in version 4
         CStrandRow::ms_oldHarpPoints[ZoneBreakType::Start].push_back(WBFL::System::Read<Float64>(pStrLoad, _T("XStart"))); // retain old value for processing later
      }

      m_Y[ZoneBreakType::Start] = WBFL::System::Read<Float64>(pStrLoad, _T("YStart"));

      m_Face[ZoneBreakType::Start] = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("FaceStart")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);

      // added in version 2
      if (1 < version)
      {

         if (version < 4)
         {
            // removed in version 4
            CStrandRow::ms_oldHarpPoints[ZoneBreakType::LeftBreak].push_back(WBFL::System::Read<Float64>(pStrLoad, _T("XLHP"))); // retain old value for processing later
         }

         m_Y[ZoneBreakType::LeftBreak] = WBFL::System::Read<Float64>(pStrLoad, _T("YLHP"));

         m_Face[ZoneBreakType::LeftBreak] = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("FaceLHP")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);


         if (version < 4)
         {
            // removed in version 4
            CStrandRow::ms_oldHarpPoints[ZoneBreakType::RightBreak].push_back(WBFL::System::Read<Float64>(pStrLoad, _T("XRHP"))); // retain old value for processing later
         }

         m_Y[ZoneBreakType::RightBreak] = WBFL::System::Read<Float64>(pStrLoad, _T("YRHP"));

         m_Face[ZoneBreakType::RightBreak] = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("FaceRHP")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);
      }


      if ( 2 < version && version < 4)
      {
         // added in version 3
         // removed in version 4
         CStrandRow::ms_oldHarpPoints[ZoneBreakType::End].push_back(WBFL::System::Read<Float64>(pStrLoad, _T("XEnd"))); // retain old value for processing later
      }

      m_Y[ZoneBreakType::End] = WBFL::System::Read<Float64>(pStrLoad, _T("YEnd"));

      m_Face[ZoneBreakType::End] = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("FaceEnd")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);

      // removed in version 2
      if ( version < 2 )
      {
         m_StrandType = (WBFL::System::Read<bool>(pStrLoad, _T("IsTemporaryStrand")) ? pgsTypes::Temporary : pgsTypes::Straight);
      }

      m_bIsExtendedStrand[pgsTypes::metStart] = WBFL::System::Read<bool>(pStrLoad, _T("IsExtendedStrandStart"));

      m_bIsExtendedStrand[pgsTypes::metEnd] = WBFL::System::Read<bool>(pStrLoad, _T("IsExtendedStrandEnd"));

      m_bIsDebonded[pgsTypes::metStart] = WBFL::System::Read<bool>(pStrLoad, _T("IsDebondedStart"));

      m_bIsDebonded[pgsTypes::metEnd] = WBFL::System::Read<bool>(pStrLoad, _T("IsDebondedEnd"));

      m_DebondLength[pgsTypes::metStart] = WBFL::System::Read<Float64>(pStrLoad, _T("DebondLengthStart"));

      m_DebondLength[pgsTypes::metEnd] = WBFL::System::Read<Float64>(pStrLoad, _T("DebondLengthEnd"));

      // if the debond length is zero, the strand isn't actually debonded... force the debond setting to false
      if (m_bIsDebonded[pgsTypes::metStart] && IsZero(m_DebondLength[pgsTypes::metStart]))
         m_bIsDebonded[pgsTypes::metStart] = false;

      if (m_bIsDebonded[pgsTypes::metEnd] && IsZero(m_DebondLength[pgsTypes::metEnd]))
         m_bIsDebonded[pgsTypes::metEnd] = false;

      pStrLoad->EndUnit();
   }
   catch(...)
   {
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }
}

/////////////////////////////////////////////////////////////////////////////////////
CStrandData::CStrandData()
{
   for ( int i = 0; i < 3; i++ )
   {
      m_StrandMaterial[i] = WBFL::LRFD::StrandPool::GetInstance()->FindStrand(WBFL::Materials::PsStrand::Grade::Gr1860,
                                                                     WBFL::Materials::PsStrand::Type::LowRelaxation,
                                                                     WBFL::Materials::PsStrand::Coating::None, 
                                                                     WBFL::Materials::PsStrand::Size::D1524);
   }

   m_HarpPoint[ZoneBreakType::Start]    =  0.0; // 0% length = left end
   m_HarpPoint[ZoneBreakType::LeftBreak]  = -0.4; // 40% length
   m_HarpPoint[ZoneBreakType::RightBreak] = -0.6; // 60% length
   m_HarpPoint[ZoneBreakType::End]      = -1.0; // 100% length = right end

   ResetPrestressData();

   m_NumPermStrandsType = pgsTypes::sdtStraightHarped;
   m_bConvertExtendedStrands = false;
}  

CStrandData::~CStrandData()
{
}

//======================== OPERATORS  =======================================
bool CStrandData::operator==(const CStrandData& rOther) const
{
   for ( Uint16 i = 0; i < 3; i++ )
   {
      if ( m_StrandMaterial[i] != rOther.m_StrandMaterial[i] )
      {
         return false;
      }
   }

   if (m_NumPermStrandsType != rOther.m_NumPermStrandsType)
   {
      return false;
   }

   if ( IsDirectStrandModel(m_NumPermStrandsType))
   {
      for (Uint16 i = 0; i < 4; i++)
      {
         if (!IsEqual(m_HarpPoint[i], rOther.m_HarpPoint[i]))
         {
            return false;
         }
      }

      if ( m_StrandRows.size() != rOther.m_StrandRows.size() )
      {
         return false;
      }

      CStrandRowCollection::const_iterator iter(m_StrandRows.begin());
      CStrandRowCollection::const_iterator iterEnd(m_StrandRows.end());
      CStrandRowCollection::const_iterator otherIter(rOther.m_StrandRows.begin());
      for ( ; iter != iterEnd; iter++, otherIter++ )
      {
         const CStrandRow& strandRow(*iter);
         const CStrandRow& otherStrandRow(*otherIter);
         if ( strandRow != otherStrandRow )
         {
            return false;
         }
      }
   }
   else if ( m_NumPermStrandsType == pgsTypes::sdtDirectSelection )
   {
      if ( m_StraightStrandFill != rOther.m_StraightStrandFill )
      {
         return false;
      }

      if ( m_HarpedStrandFill != rOther.m_HarpedStrandFill )
      {
         return false;
      }

      if ( m_TemporaryStrandFill != rOther.m_TemporaryStrandFill )
      {
         return false;
      }
   }

   for ( Uint16 i = 0; i < 4; i++ )
   {
      if ( m_bPjackCalculated[i] != rOther.m_bPjackCalculated[i] )
      {
         return false;
      }

      if ( m_Nstrands[i] != rOther.m_Nstrands[i] )
      {
         return false;
      }

      if ( !IsEqual(m_Pjack[i],rOther.m_Pjack[i]) )
      {
         return false;
      }

      if (i<3)
      {
         if ( m_Debond[i] != rOther.m_Debond[i] )
         {
            return false;
         }
      }
   }

   if ( m_HsoHpMeasurement != rOther.m_HsoHpMeasurement )
   {
      return false;
   }

   if ( m_HsoEndMeasurement != rOther.m_HsoEndMeasurement )
   {
      return false;
   }

   for ( int i = 0; i < 2; i++ )
   {
      if ( m_HpOffsetAtEnd[i] != rOther.m_HpOffsetAtEnd[i] )
      {
         return false;
      }

      if ( m_HpOffsetAtHp[i] != rOther.m_HpOffsetAtHp[i] )
      {
         return false;
      }
   }

   if ( m_TempStrandUsage != rOther.m_TempStrandUsage )
   {
      return false;
   }

   if ( m_AdjustableStrandType != rOther.m_AdjustableStrandType )
   {
      return false;
   }

   if ( m_bSymmetricDebond != rOther.m_bSymmetricDebond )
   {
      return false;
   }

   for ( int i = 0; i < 3; i++ )
   {
      if ( m_NextendedStrands[i][pgsTypes::metStart] != rOther.m_NextendedStrands[i][pgsTypes::metStart] )
      {
         return false;
      }

      if ( m_NextendedStrands[i][pgsTypes::metEnd] != rOther.m_NextendedStrands[i][pgsTypes::metEnd] )
      {
         return false;
      }
   }

   return true;
}

bool CStrandData::operator!=(const CStrandData& rOther) const
{
   return !operator==(rOther);
}

void CStrandData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress,Float64* pVersion)
{
   try
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("PrestressData"));  // named this for historical reasons
      Float64 version = pStrLoad->GetVersion();
      *pVersion = version;

      if (version<6.0)
      {
         m_HsoEndMeasurement = hsoLEGACY;
      }
      else
      {
         m_HsoEndMeasurement = (HarpedStrandOffsetType)(WBFL::System::Read<Int32>(pStrLoad, _T("HsoEndMeasurement")));
      }

      if ( version < 16 )
      {
         const auto hpOffsetAtEndValue = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtEnd"));
         m_HpOffsetAtEnd[pgsTypes::metStart] = hpOffsetAtEndValue;
         m_HpOffsetAtEnd[pgsTypes::metEnd]   = hpOffsetAtEndValue;
      }
      else
      {
         m_HpOffsetAtEnd[pgsTypes::metStart] = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtStart"));
         m_HpOffsetAtEnd[pgsTypes::metEnd]   = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtEnd"));
      }

      if (version<6.0)
      {
         m_HsoHpMeasurement = hsoLEGACY;
      }
      else
      {
         m_HsoHpMeasurement = (HarpedStrandOffsetType)(WBFL::System::Read<Int32>(pStrLoad, _T("HsoHpMeasurement")));
      }

      if ( version < 16 )
      {
         const auto hpOffsetAtHpValue = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtHp"));
         m_HpOffsetAtHp[pgsTypes::metStart] = hpOffsetAtHpValue;
         m_HpOffsetAtHp[pgsTypes::metEnd]   = hpOffsetAtHpValue;
      }
      else
      {
         m_HpOffsetAtHp[pgsTypes::metStart] = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtHp1"));
         m_HpOffsetAtHp[pgsTypes::metEnd]   = WBFL::System::Read<Float64>(pStrLoad, _T("HpOffsetAtHp2"));
      }

      if (version<8.0)
      {
         m_NumPermStrandsType = pgsTypes::sdtStraightHarped;
      }
      else
      {
         m_NumPermStrandsType = (pgsTypes::StrandDefinitionType)WBFL::System::Read<Int32>(pStrLoad, _T("NumPermStrandsType"));
      }

      if (IsDirectStrandModel(m_NumPermStrandsType))
      {
         // added in version 13 for sdtDirectRowInput and version 17 for sdtDirectStrandInput
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("StrandRows"));

         Float64 strand_row_version = pStrLoad->GetVersion();
         if (1 < strand_row_version)
         {
            // added in version 2.0 of StrandRows
            WBFL::System::BeginRequiredUnit(pStrLoad, _T("HarpPoints"));
            m_HarpPoint[ZoneBreakType::Start] = WBFL::System::Read<Float64>(pStrLoad, _T("Start"));

            m_HarpPoint[ZoneBreakType::LeftBreak] = WBFL::System::Read<Float64>(pStrLoad, _T("LeftHP"));

            m_HarpPoint[ZoneBreakType::RightBreak] = WBFL::System::Read<Float64>(pStrLoad, _T("RightHP"));

            m_HarpPoint[ZoneBreakType::End] = WBFL::System::Read<Float64>(pStrLoad, _T("End"));

            pStrLoad->EndUnit(); // HarpPoints
         }

         IndexType nRows = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
         for ( RowIndexType rowIdx = 0; rowIdx < nRows; rowIdx++ )
         {
            CStrandRow strandRow;
            strandRow.Load(pStrLoad,pProgress);
            m_StrandRows.push_back(strandRow);
         }
         pStrLoad->EndUnit(); // StrandRows
         std::sort(m_StrandRows.begin(),m_StrandRows.end());

         // Before version 4 of CStrandRow data we each individual strand row could
         // define its own harp point locations. This gave us the possibility of many, many
         // harp points. In version 4, we moved a single harp point definition to CStrandData.
         // To deal with older files, we capture the old harp point definition from each strand
         // row in a static data member of CStrandRow. Use the old data, if present, to
         // define the harp point locations
         for (int i = 0; i < 4; i++)
         {
            if (0 < CStrandRow::ms_oldHarpPoints[i].size())
            {
               // for lack of anything better/easier, just use the first value
               m_HarpPoint[i] = CStrandRow::ms_oldHarpPoints[i].front();
            }
         }
      }
      else
      {
         // stopped write this out in version 13 if NumPerStrandType is sdtDirectRowInput
         m_Nstrands[pgsTypes::Harped] = WBFL::System::ReadCount(pStrLoad, _T("NumHarpedStrands"), WBFL::System::MaxCount);

         m_Nstrands[pgsTypes::Straight] = WBFL::System::ReadCount(pStrLoad, _T("NumStraightStrands"), WBFL::System::MaxCount);

         m_Nstrands[pgsTypes::Temporary] = WBFL::System::ReadCount(pStrLoad, _T("NumTempStrands"), WBFL::System::MaxCount);

         if (version<8.0)
         {
            m_Nstrands[pgsTypes::Permanent] = 0;
         }
         else
         {
            m_Nstrands[pgsTypes::Permanent] = WBFL::System::ReadCount(pStrLoad, _T("NumPermanentStrands"), WBFL::System::MaxCount);
         }
         
         if ( 12 <= version )
         {
            // added in version 12
            WBFL::System::BeginRequiredUnit(pStrLoad, _T("ExtendedStrands"));

            Float64 extendedStrandVersion = pStrLoad->GetVersion();
            if ( extendedStrandVersion < 2.0 )
            {
               m_bConvertExtendedStrands = true;
            }

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Start"));

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Straight"));
            StrandIndexType nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Straight][pgsTypes::metStart].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Straight

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Harped"));
            nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Harped][pgsTypes::metStart].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Harped

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Temporary"));
            nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metStart].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Temporary
            pStrLoad->EndUnit(); // Start

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("End"));
            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Straight"));
            nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Straight][pgsTypes::metEnd].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Straight

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Harped"));
            nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Harped][pgsTypes::metEnd].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Harped

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("Temporary"));
            nStrands = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
            for ( StrandIndexType idx = 0; idx < nStrands; idx++ )
            {
               StrandIndexType strandIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
               m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metEnd].push_back(strandIdx);
            }
            pStrLoad->EndUnit(); // Temporary
            pStrLoad->EndUnit(); // End

            pStrLoad->EndUnit(); // ExtendedStrands

            // Was a bug in the design algorithm pre-2.9 that allowed extended strand data to creep in if there were no 
            // strands. Kill this data if it exists
            if( m_Nstrands[pgsTypes::Straight] == 0)
            {
               m_NextendedStrands[pgsTypes::Straight][pgsTypes::metStart].clear();
               m_NextendedStrands[pgsTypes::Straight][pgsTypes::metEnd].clear();
            }
         }

         if (12 <= version && m_NumPermStrandsType == pgsTypes::sdtDirectSelection)
         {
            WBFL::System::BeginRequiredUnit(pStrLoad, _T("DirectSelectStrandFill"));

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("StraightStrands"));
            StrandIndexType nums = WBFL::System::ReadCount(pStrLoad, _T("NumStraightFill"), WBFL::System::MaxCount);
            for (StrandIndexType is=0; is<nums; is++)
            {
               CDirectStrandFillInfo fi;
               fi.Load(pStrLoad);
               m_StraightStrandFill.AddFill(fi);
            }
            pStrLoad->EndUnit();

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("HarpedStrands"));
            nums = WBFL::System::ReadCount(pStrLoad, _T("NumHarpedFill"), WBFL::System::MaxCount);
            for (StrandIndexType is=0; is<nums; is++)
            {
               CDirectStrandFillInfo fi;
               fi.Load(pStrLoad);
               m_HarpedStrandFill.AddFill(fi);
            }
            pStrLoad->EndUnit();

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("TemporaryStrands"));
            nums = WBFL::System::ReadCount(pStrLoad, _T("NumTemporaryFill"), WBFL::System::MaxCount);
            for (StrandIndexType is=0; is<nums; is++)
            {
               CDirectStrandFillInfo fi;
               fi.Load(pStrLoad);
               m_TemporaryStrandFill.AddFill(fi);
            }
            pStrLoad->EndUnit();

            pStrLoad->EndUnit(); // end DirectSelectStrandFill
         }
      }

      m_Pjack[pgsTypes::Harped] = WBFL::System::Read<Float64>(pStrLoad, _T("PjHarped"));

      m_Pjack[pgsTypes::Straight] = WBFL::System::Read<Float64>(pStrLoad, _T("PjStraight"));

      m_Pjack[pgsTypes::Temporary] = WBFL::System::Read<Float64>(pStrLoad, _T("PjTemp"));

      if (version<8.0)
      {
         m_Pjack[pgsTypes::Permanent] = 0.0;
      }
      else
      {
         m_Pjack[pgsTypes::Permanent] = WBFL::System::Read<Float64>(pStrLoad, _T("PjPermanent"));
      }

      m_bPjackCalculated[pgsTypes::Harped] = (WBFL::System::Read<Int32>(pStrLoad, _T("CalcPjHarped"))!=0);

      m_bPjackCalculated[pgsTypes::Straight] = (WBFL::System::Read<Int32>(pStrLoad, _T("CalcPjStraight"))!=0);

      m_bPjackCalculated[pgsTypes::Temporary] = (WBFL::System::Read<Int32>(pStrLoad, _T("CalcPjTemp"))!=0);

      if (version<8.0)
      {
         m_bPjackCalculated[pgsTypes::Permanent] = false;
      }
      else
      {
         m_bPjackCalculated[pgsTypes::Permanent] = (WBFL::System::Read<Int32>(pStrLoad, _T("CalcPjPermanent"))!=0);
      }

      m_LastUserPjack[pgsTypes::Harped] = WBFL::System::Read<Float64>(pStrLoad, _T("LastUserPjHarped"));

      m_LastUserPjack[pgsTypes::Straight] = WBFL::System::Read<Float64>(pStrLoad, _T("LastUserPjStraight"));

      m_LastUserPjack[pgsTypes::Temporary] = WBFL::System::Read<Float64>(pStrLoad, _T("LastUserPjTemp"));

      if (version<8.0)
      {
         m_LastUserPjack[pgsTypes::Permanent] = 0.0;
      }
      else
      {
         m_LastUserPjack[pgsTypes::Permanent] = WBFL::System::Read<Float64>(pStrLoad, _T("LastUserPjPermanent"));
      }

      if ( version < 3.1 )
      {
         m_TempStrandUsage = pgsTypes::ttsPretensioned;
      }
      else
      {
         m_TempStrandUsage = (pgsTypes::TTSUsage)WBFL::System::Read<Int32>(pStrLoad, _T("TempStrandUsage"));
      }

      // in an earlier version of the constructor for this class,
      // TempStrandUsage was not initialized properly. This caused the variable to
      // be unset and bogus values to be stored... if the value of TempStrandUsage is
      // bogus, set it to a reasonable value
      if ( m_TempStrandUsage != pgsTypes::ttsPretensioned && 
           m_TempStrandUsage != pgsTypes::ttsPTBeforeShipping && 
           m_TempStrandUsage != pgsTypes::ttsPTBeforeLifting && 
           m_TempStrandUsage != pgsTypes::ttsPTAfterLifting )
      {
         m_TempStrandUsage = pgsTypes::ttsPretensioned;
      }


      if (14.0 <= version)
      {
         m_AdjustableStrandType = (pgsTypes::AdjustableStrandType)WBFL::System::Read<Int32>(pStrLoad, _T("AdjustableStrandType"));
      }
      else
      {
         // At this point we can assume that very old versions are harped. Howeve, very recent versions were set
         // in the library, but we can't know that at this time. So set to harped and fix the descrepancy 
         // later when resolving library conflicts
         m_AdjustableStrandType = pgsTypes::asHarped;
      }

      if ( 5.0 <= version && !IsDirectStrandModel(m_NumPermStrandsType))
      {
         // not writing this data if NumPermStrandsType is sdtDirectRowInput... this was added in version 13 of the data block
         // not writing this data if NumPermStrandsType is sdtDirectStrandInput... this was added in version 17 of the data block

         m_bSymmetricDebond = (WBFL::System::Read<Int32>(pStrLoad, _T("SymmetricDebond")) != 0);

         m_Debond[pgsTypes::Straight].clear();
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("StraightStrandDebonding"));
         long nDebondInfo;
         nDebondInfo = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("DebondInfoCount"), WBFL::System::MaxCount));

         int i = 0;
         for ( i = 0; i < nDebondInfo; i++ )
         {
            CDebondData debond_info;
            debond_info.Load(pStrLoad,pProgress);
            if(0 < debond_info.Length[pgsTypes::metStart] || 0 < debond_info.Length[pgsTypes::metEnd])
               m_Debond[pgsTypes::Straight].push_back(debond_info);
         }
         pStrLoad->EndUnit();


         m_Debond[pgsTypes::Harped].clear();
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("HarpedStrandDebonding"));
         nDebondInfo = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("DebondInfoCount"), WBFL::System::MaxCount));

         for ( i = 0; i < nDebondInfo; i++ )
         {
            CDebondData debond_info;
            debond_info.Load(pStrLoad,pProgress);
            if (0 < debond_info.Length[pgsTypes::metStart] || 0 < debond_info.Length[pgsTypes::metEnd])
               m_Debond[pgsTypes::Harped].push_back(debond_info);
         }
         pStrLoad->EndUnit();


         m_Debond[pgsTypes::Temporary].clear();
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("TemporaryStrandDebonding"));
         nDebondInfo = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("DebondInfoCount"), WBFL::System::MaxCount));

         for ( i = 0; i < nDebondInfo; i++ )
         {
            CDebondData debond_info;
            debond_info.Load(pStrLoad,pProgress);
            if (0 < debond_info.Length[pgsTypes::metStart] || 0 < debond_info.Length[pgsTypes::metEnd])
               m_Debond[pgsTypes::Temporary].push_back(debond_info);
         }
         pStrLoad->EndUnit();
      }


      if ( version < 9 )
      {
         m_StrandMaterial[pgsTypes::Straight]  = 0; // not used in pre-version 9 of this data block
         m_StrandMaterial[pgsTypes::Harped]    = 0; // not used in pre-version 9 of this data block
         m_StrandMaterial[pgsTypes::Temporary] = 0; // not used in pre-version 9 of this data block
         // the Project Agent will set this value later
      }
      else if ( version < 11 )
      {
         const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();

         Int64 key = WBFL::System::Read<Int32>(pStrLoad, _T("StrandMaterialKey"));
         if ( version < 15 )
         {
            WBFL::System::SetFlags(key, +WBFL::Materials::PsStrand::Coating::None); // add default encoding for stand coating type... added in version 15
         }
         m_StrandMaterial[pgsTypes::Straight] = WBFL::System::RequireFound(pPool->FindStrand(key), _T("strand material"));
         ATLASSERT(m_StrandMaterial[pgsTypes::Straight] != 0);
         m_StrandMaterial[pgsTypes::Harped]    = m_StrandMaterial[pgsTypes::Straight];
         m_StrandMaterial[pgsTypes::Temporary] = m_StrandMaterial[pgsTypes::Straight];
      }
      else
      {
         const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();

         Int64 key = WBFL::System::Read<Int32>(pStrLoad, _T("StraightStrandMaterialKey"));
         if ( version < 15 )
         {
            WBFL::System::SetFlags(key, +WBFL::Materials::PsStrand::Coating::None); // add default encoding for stand coating type... added in version 15
         }
         m_StrandMaterial[pgsTypes::Straight] = WBFL::System::RequireFound(pPool->FindStrand(key), _T("strand material"));

         key = WBFL::System::Read<Int32>(pStrLoad, _T("HarpedStrandMaterialKey"));
         if ( version < 15 )
         {
            WBFL::System::SetFlags(key, +WBFL::Materials::PsStrand::Coating::None); // add default encoding for stand coating type... added in version 15
         }
         m_StrandMaterial[pgsTypes::Harped] = WBFL::System::RequireFound(pPool->FindStrand(key), _T("strand material"));

         key = WBFL::System::Read<Int32>(pStrLoad, _T("TemporaryStrandMaterialKey"));
         if ( version < 15 )
         {
            WBFL::System::SetFlags(key, +WBFL::Materials::PsStrand::Coating::None); // add default encoding for stand coating type... added in version 15
         }
         m_StrandMaterial[pgsTypes::Temporary] = WBFL::System::RequireFound(pPool->FindStrand(key), _T("strand material"));
      }

      // before version 10, there was other data in this unit.
      // the parent object will load it and end the unit,
      // otherwise, end it here
      if ( 9 < version )
      {
         pStrLoad->EndUnit(); // end PrestressData
      }
   }
   catch(...)
   {
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }

   if ( IsDirectStrandModel(m_NumPermStrandsType))
   {
      ProcessStrandRowData();
   }
}

void CStrandData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("PrestressData"),17.0);

   pStrSave->Property(_T("HsoEndMeasurement"), m_HsoEndMeasurement);
   pStrSave->Property(_T("HpOffsetAtStart"), m_HpOffsetAtEnd[pgsTypes::metStart]); // added in version 16
   pStrSave->Property(_T("HpOffsetAtEnd"), m_HpOffsetAtEnd[pgsTypes::metEnd]);
   pStrSave->Property(_T("HsoHpMeasurement"), m_HsoHpMeasurement);
   pStrSave->Property(_T("HpOffsetAtHp1"), m_HpOffsetAtHp[pgsTypes::metStart]); // changed in version 16
   pStrSave->Property(_T("HpOffsetAtHp2"), m_HpOffsetAtHp[pgsTypes::metEnd]); // added in version 16

   pStrSave->Property(_T("NumPermStrandsType"), m_NumPermStrandsType);

   if ( IsDirectStrandModel(m_NumPermStrandsType))
   {
      // added in version 13 for sdtDirectRowInput and version 17 for sdtDirectStrandInput
      pStrSave->BeginUnit(_T("StrandRows"),2.0);
      
      pStrSave->BeginUnit(_T("HarpPoints"), 1.0); // added in version 2 of StrandRows
      pStrSave->Property(_T("Start"), m_HarpPoint[ZoneBreakType::Start]);
      pStrSave->Property(_T("LeftHP"), m_HarpPoint[ZoneBreakType::LeftBreak]);
      pStrSave->Property(_T("RightHP"), m_HarpPoint[ZoneBreakType::RightBreak]);
      pStrSave->Property(_T("End"), m_HarpPoint[ZoneBreakType::End]);
      pStrSave->EndUnit(); // HarpPoints

      pStrSave->Property(_T("Count"), m_StrandRows.size());
      CStrandRowCollection::iterator iter(m_StrandRows.begin());
      CStrandRowCollection::iterator iterEnd(m_StrandRows.end());
      for ( ; iter != iterEnd; iter++ )
      {
         CStrandRow& strandRow(*iter);
         strandRow.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit(); // StrandRows
   }
   else
   {
      // stopped writing this out in version 13 if NumPerStrandType is sdtDirectRowInput
      pStrSave->Property(_T("NumHarpedStrands"), m_Nstrands[pgsTypes::Harped]);
      pStrSave->Property(_T("NumStraightStrands"), m_Nstrands[pgsTypes::Straight]);
      pStrSave->Property(_T("NumTempStrands"), m_Nstrands[pgsTypes::Temporary]);
      pStrSave->Property(_T("NumPermanentStrands"), m_Nstrands[pgsTypes::Permanent]);


      // added in version 12
      pStrSave->BeginUnit(_T("ExtendedStrands"),2.0); // storing grid index in version 2 (version 1 was strand index)
      pStrSave->BeginUnit(_T("Start"),1.0);
      pStrSave->BeginUnit(_T("Straight"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Straight][pgsTypes::metStart].size());
      std::vector<GridIndexType>::iterator iter(m_NextendedStrands[pgsTypes::Straight][pgsTypes::metStart].begin());
      std::vector<GridIndexType>::iterator end(m_NextendedStrands[pgsTypes::Straight][pgsTypes::metStart].end());
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Straight

      pStrSave->BeginUnit(_T("Harped"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Harped][pgsTypes::metStart].size());
      iter = m_NextendedStrands[pgsTypes::Harped][pgsTypes::metStart].begin();
      end  = m_NextendedStrands[pgsTypes::Harped][pgsTypes::metStart].end();
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Harped

      pStrSave->BeginUnit(_T("Temporary"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metStart].size());
      iter = m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metStart].begin();
      end  = m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metStart].end();
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Temporary
       pStrSave->EndUnit(); // Start

      pStrSave->BeginUnit(_T("End"),1.0);
      pStrSave->BeginUnit(_T("Straight"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Straight][pgsTypes::metEnd].size());
      iter = m_NextendedStrands[pgsTypes::Straight][pgsTypes::metEnd].begin();
      end  = m_NextendedStrands[pgsTypes::Straight][pgsTypes::metEnd].end();
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Straight

      pStrSave->BeginUnit(_T("Harped"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Harped][pgsTypes::metEnd].size());
      iter = m_NextendedStrands[pgsTypes::Harped][pgsTypes::metEnd].begin();
      end  = m_NextendedStrands[pgsTypes::Harped][pgsTypes::metEnd].end();
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Harped

      pStrSave->BeginUnit(_T("Temporary"),1.0);
      pStrSave->Property(_T("Count"), m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metEnd].size());
      iter = m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metEnd].begin();
      end  = m_NextendedStrands[pgsTypes::Temporary][pgsTypes::metEnd].end();
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("Strand"), *iter);
      }
      pStrSave->EndUnit(); // Temporary
      pStrSave->EndUnit(); // End
      pStrSave->EndUnit(); // ExtendedStrands

      if (m_NumPermStrandsType == pgsTypes::sdtDirectSelection)
      {
         // Added this in version 12
         pStrSave->BeginUnit(_T("DirectSelectStrandFill"), 1.0);

         pStrSave->BeginUnit(_T("StraightStrands"), 1.0);
         pStrSave->Property(_T("NumStraightFill"), StrandIndexType(m_StraightStrandFill.size()));
         for (CDirectStrandFillCollection::const_iterator its=m_StraightStrandFill.begin(); its!=m_StraightStrandFill.end(); its++)
         {
            its->Save(pStrSave);
         }
         pStrSave->EndUnit();

         pStrSave->BeginUnit(_T("HarpedStrands"), 1.0);
         pStrSave->Property(_T("NumHarpedFill"), StrandIndexType(m_HarpedStrandFill.size()));
         for (CDirectStrandFillCollection::const_iterator its=m_HarpedStrandFill.begin(); its!=m_HarpedStrandFill.end(); its++)
         {
            its->Save(pStrSave);
         }
         pStrSave->EndUnit();

         pStrSave->BeginUnit(_T("TemporaryStrands"), 1.0);
         pStrSave->Property(_T("NumTemporaryFill"), StrandIndexType(m_TemporaryStrandFill.size()));
         for (CDirectStrandFillCollection::const_iterator its=m_TemporaryStrandFill.begin(); its!=m_TemporaryStrandFill.end(); its++)
         {
            its->Save(pStrSave);
         }
         pStrSave->EndUnit();

         pStrSave->EndUnit(); // DirectSelectStrandFill
      }
   }

   pStrSave->Property(_T("PjHarped"), m_Pjack[pgsTypes::Harped]);
   pStrSave->Property(_T("PjStraight"), m_Pjack[pgsTypes::Straight]);
   pStrSave->Property(_T("PjTemp"), m_Pjack[pgsTypes::Temporary]);
   pStrSave->Property(_T("PjPermanent"), m_Pjack[pgsTypes::Permanent]);
   pStrSave->Property(_T("CalcPjHarped"), m_bPjackCalculated[pgsTypes::Harped]);
   pStrSave->Property(_T("CalcPjStraight"), m_bPjackCalculated[pgsTypes::Straight]);
   pStrSave->Property(_T("CalcPjTemp"), m_bPjackCalculated[pgsTypes::Temporary]);
   pStrSave->Property(_T("CalcPjPermanent"), m_bPjackCalculated[pgsTypes::Permanent]);
   pStrSave->Property(_T("LastUserPjHarped"), m_LastUserPjack[pgsTypes::Harped]);
   pStrSave->Property(_T("LastUserPjStraight"), m_LastUserPjack[pgsTypes::Straight]);
   pStrSave->Property(_T("LastUserPjTemp"), m_LastUserPjack[pgsTypes::Temporary]);
   pStrSave->Property(_T("LastUserPjPermanent"), m_LastUserPjack[pgsTypes::Permanent]);
   pStrSave->Property(_T("TempStrandUsage"), m_TempStrandUsage);
   pStrSave->Property(_T("AdjustableStrandType"), m_AdjustableStrandType); // added version 14.

   if ( IsGridBasedStrandModel(m_NumPermStrandsType))
   {
      // not writing this data if NumPermStrandsType is sdtDirectRowInput... this was added in version 13 of the data block
      pStrSave->Property(_T("SymmetricDebond"), m_bSymmetricDebond);

      pStrSave->BeginUnit(_T("StraightStrandDebonding"),1.0);
      StrandIndexType nDebondInfo = m_Debond[pgsTypes::Straight].size();
      pStrSave->Property(_T("DebondInfoCount"), nDebondInfo);
      std::vector<CDebondData>::iterator debond_iter;
      for ( debond_iter = m_Debond[pgsTypes::Straight].begin(); debond_iter != m_Debond[pgsTypes::Straight].end(); debond_iter++ )
      {
         CDebondData& debond_info = *debond_iter;
         debond_info.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit(); // StraightStrandDebonding


      pStrSave->BeginUnit(_T("HarpedStrandDebonding"),1.0);
      nDebondInfo = m_Debond[pgsTypes::Harped].size();
      pStrSave->Property(_T("DebondInfoCount"), nDebondInfo);
      for ( debond_iter = m_Debond[pgsTypes::Harped].begin(); debond_iter != m_Debond[pgsTypes::Harped].end(); debond_iter++ )
      {
         CDebondData& debond_info = *debond_iter;
         debond_info.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit(); // HarpedStrandDebonding


      pStrSave->BeginUnit(_T("TemporaryStrandDebonding"),1.0);
      nDebondInfo = m_Debond[pgsTypes::Temporary].size();
      pStrSave->Property(_T("DebondInfoCount"), nDebondInfo);
      for ( debond_iter = m_Debond[pgsTypes::Temporary].begin(); debond_iter != m_Debond[pgsTypes::Temporary].end(); debond_iter++ )
      {
         CDebondData& debond_info = *debond_iter;
         debond_info.Save(pStrSave,pProgress);
      }
      pStrSave->EndUnit(); // TemporaryStrandDebonding
   }


   ///////////////// Added with data block version 11
   // version 15... strand pool key began including a value for strand coating type
   const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();
   Int64 key = pPool->GetStrandKey(m_StrandMaterial[pgsTypes::Straight]);
   pStrSave->Property(_T("StraightStrandMaterialKey"), key);
   
   key = pPool->GetStrandKey(m_StrandMaterial[pgsTypes::Harped]);
   pStrSave->Property(_T("HarpedStrandMaterialKey"), key);
   
   key = pPool->GetStrandKey(m_StrandMaterial[pgsTypes::Temporary]);
   pStrSave->Property(_T("TemporaryStrandMaterialKey"), key);

   pStrSave->EndUnit(); // PrestressData
}

void CStrandData::ClearExtendedStrands()
{
   for (int i = 0; i < 3; i++)
   {
      pgsTypes::StrandType strandType = (pgsTypes::StrandType)i;
      for (int j = 0; j < 2; j++)
      {
         pgsTypes::MemberEndType endType = (pgsTypes::MemberEndType)j;
         m_NextendedStrands[strandType][endType].clear();
      }
   }
}

void CStrandData::ClearExtendedStrands(pgsTypes::StrandType strandType,pgsTypes::MemberEndType endType)
{
   m_NextendedStrands[strandType][endType].clear();
}

void CStrandData::ClearDebondData(pgsTypes::StrandType strandType)
{
   m_Debond[strandType].clear();
}

void CStrandData::ClearDebondData()
{
   for (int i = 0; i < 3; i++)
   {
      pgsTypes::StrandType strandType = (pgsTypes::StrandType)i;
      m_Debond[strandType].clear();
   }
}

void CStrandData::SetTotalPermanentNstrands(StrandIndexType nPermanent,StrandIndexType nStraight, StrandIndexType nHarped)
{
   ATLASSERT(nPermanent==nStraight+nHarped);

   if (m_NumPermStrandsType != pgsTypes::sdtTotal)
   {
      // Fill type change - clear and direct fill data
      ClearDirectFillData();

      m_NumPermStrandsType = pgsTypes::sdtTotal;
   }

   m_Nstrands[pgsTypes::Permanent] = nPermanent;
   m_Nstrands[pgsTypes::Straight]  = nStraight;
   m_Nstrands[pgsTypes::Harped]    = nHarped;
}

void CStrandData::SetHarpedStraightNstrands(StrandIndexType nStraight, StrandIndexType nHarped)
{
   if (m_NumPermStrandsType != pgsTypes::sdtStraightHarped)
   {
      // Fill type change - clear and direct fill data
      ClearDirectFillData();

      m_NumPermStrandsType = pgsTypes::sdtStraightHarped;
   }

   m_Nstrands[pgsTypes::Permanent] = nStraight+nHarped;
   m_Nstrands[pgsTypes::Straight]  = nStraight;
   m_Nstrands[pgsTypes::Harped]    = nHarped;
}

void CStrandData::SetTemporaryNstrands(StrandIndexType nStrands)
{
   ATLASSERT(m_NumPermStrandsType != pgsTypes::sdtDirectSelection); // if changing fill mode - don't change temp strands first

   m_Nstrands[pgsTypes::Temporary] = nStrands;
}

void CStrandData::SetDirectStrandFillStraight(const CDirectStrandFillCollection& rCollection)
{
   if(m_NumPermStrandsType != pgsTypes::sdtDirectSelection)
   {
      m_NumPermStrandsType = pgsTypes::sdtDirectSelection;
   }

   // make sure our collection is clean
   StrandIndexType ns = ProcessDirectFillData(rCollection, m_StraightStrandFill);

   // Update number of strands data
   m_Nstrands[pgsTypes::Straight]  = ns;
   m_Nstrands[pgsTypes::Permanent] = ns + m_Nstrands[pgsTypes::Harped];
}

const CDirectStrandFillCollection* CStrandData::GetDirectStrandFillStraight() const
{
   if(m_NumPermStrandsType == pgsTypes::sdtDirectSelection)
   {
      return &m_StraightStrandFill;
   }
   else
   {
      ATLASSERT(false);
      return nullptr;
   }
}

void CStrandData::SetDirectStrandFillHarped(const CDirectStrandFillCollection& rCollection)
{
   if(m_NumPermStrandsType != pgsTypes::sdtDirectSelection)
   {
      m_NumPermStrandsType = pgsTypes::sdtDirectSelection;
   }

   // make sure our collection is clean
   StrandIndexType ns = ProcessDirectFillData(rCollection, m_HarpedStrandFill);

   // Update number of strands data
   m_Nstrands[pgsTypes::Harped]  = ns;
   m_Nstrands[pgsTypes::Permanent] = ns + m_Nstrands[pgsTypes::Straight];
}

const CDirectStrandFillCollection* CStrandData::GetDirectStrandFillHarped() const
{
   if(m_NumPermStrandsType == pgsTypes::sdtDirectSelection)
   {
      return &m_HarpedStrandFill;
   }
   else
   {
      ATLASSERT(false);
      return nullptr;
   }
}

void CStrandData::SetDirectStrandFillTemporary(const CDirectStrandFillCollection& rCollection)
{
   if(m_NumPermStrandsType != pgsTypes::sdtDirectSelection)
   {
      m_NumPermStrandsType = pgsTypes::sdtDirectSelection;
   }

   // make sure our collection is clean
   StrandIndexType ns = ProcessDirectFillData(rCollection, m_TemporaryStrandFill);

   // Update number of strands data
   m_Nstrands[pgsTypes::Temporary]  = ns;
}

const CDirectStrandFillCollection* CStrandData::GetDirectStrandFillTemporary() const
{
   if(m_NumPermStrandsType == pgsTypes::sdtDirectSelection)
   {
      return &m_TemporaryStrandFill;
   }
   else
   {
      ATLASSERT(false);
      return nullptr;
   }
}

void CStrandData::SetHarpPoints(Float64 X0, Float64 X1, Float64 X2, Float64 X3)
{
   m_HarpPoint[ZoneBreakType::Start]    = X0;
   m_HarpPoint[ZoneBreakType::LeftBreak]  = X1;
   m_HarpPoint[ZoneBreakType::RightBreak] = X2;
   m_HarpPoint[ZoneBreakType::End]      = X3;
}

void CStrandData::GetHarpPoints(Float64* pX0, Float64* pX1, Float64* pX2, Float64* pX3) const
{
   *pX0 = m_HarpPoint[ZoneBreakType::Start];
   *pX1 = m_HarpPoint[ZoneBreakType::LeftBreak];
   *pX2 = m_HarpPoint[ZoneBreakType::RightBreak];
   *pX3 = m_HarpPoint[ZoneBreakType::End];
}

void CStrandData::AddStrandRow(const CStrandRow& strandRow)
{
   m_StrandRows.push_back(strandRow);
   ProcessStrandRowData();
}

void CStrandData::AddStrandRows(const CStrandRowCollection& strandRows)
{
   m_StrandRows.insert(m_StrandRows.end(),strandRows.begin(),strandRows.end());
   ProcessStrandRowData();
}

void CStrandData::SetStrandRows(const CStrandRowCollection& strandRows)
{
   m_StrandRows = strandRows;
   ProcessStrandRowData();
}

const CStrandRowCollection& CStrandData::GetStrandRows() const
{
   return m_StrandRows;
}

const CStrandRow* CStrandData::GetStrandRow(RowIndexType rowIdx) const
{
   return (m_StrandRows.size() <= rowIdx ? nullptr : &m_StrandRows[rowIdx]);
}

const CStrandRow* CStrandData::GetStrandRow(pgsTypes::StrandType strandType, StrandIndexType strandIdx) const
{
   IndexType typeCount = 0;
   for (const auto& strandRow : m_StrandRows)
   {
      if (strandRow.m_StrandType == strandType)
      {
         if (typeCount <= strandIdx && strandIdx < (typeCount + strandRow.m_nStrands))
         {
            return &strandRow;
         }
         typeCount += strandRow.m_nStrands;
      }
   }

   ATLASSERT(false); // should never get here or rowIdx is invalid for the strand type given
   return nullptr;
}

void CStrandData::SetStrandCount(pgsTypes::StrandType strandType,StrandIndexType nStrands)
{
   ATLASSERT(!IsDirectStrandModel(m_NumPermStrandsType));
   m_Nstrands[strandType] = nStrands;
}

StrandIndexType CStrandData::GetStrandCount(pgsTypes::StrandType strandType) const
{
   return m_Nstrands[strandType];
}

pgsTypes::AdjustableStrandType CStrandData::GetAdjustableStrandType() const
{
   return m_AdjustableStrandType;
}

void CStrandData::SetAdjustableStrandType(pgsTypes::AdjustableStrandType type)
{
   if (type != pgsTypes::asStraightOrHarped)
   {
      m_AdjustableStrandType = type;
   }
   else
   {
      ATLASSERT(false); // bridge project data should never be this value
      m_AdjustableStrandType = pgsTypes::asHarped;
   }
}

void CStrandData::AddExtendedStrand(pgsTypes::StrandType strandType,pgsTypes::MemberEndType endType,GridIndexType gridIdx)
{
   m_NextendedStrands[strandType][endType].push_back(gridIdx);
   std::sort(m_NextendedStrands[strandType][endType].begin(),m_NextendedStrands[strandType][endType].end());
}

const std::vector<GridIndexType>& CStrandData::GetExtendedStrands(pgsTypes::StrandType strandType,pgsTypes::MemberEndType endType) const
{
   return m_NextendedStrands[strandType][endType];
}

std::vector<GridIndexType>& CStrandData::GetExtendedStrands(pgsTypes::StrandType strandType, pgsTypes::MemberEndType endType)
{
   return m_NextendedStrands[strandType][endType];
}

void CStrandData::SetExtendedStrands(pgsTypes::StrandType strandType,pgsTypes::MemberEndType endType,const std::vector<StrandIndexType>& extStrands)
{
   m_NextendedStrands[strandType][endType] = extStrands;
}

bool CStrandData::IsExtendedStrand(pgsTypes::StrandType strandType,GridIndexType gridIdx,pgsTypes::MemberEndType endType) const
{
   std::vector<GridIndexType>::const_iterator found = std::find(m_NextendedStrands[strandType][endType].begin(),m_NextendedStrands[strandType][endType].end(),gridIdx);
   return found != m_NextendedStrands[strandType][endType].end();
}

StrandIndexType CStrandData::GetExtendedStrandCount(pgsTypes::StrandType strandType, pgsTypes::MemberEndType endType) const
{
   if (strandType == pgsTypes::Permanent)
   {
      ATLASSERT(false); // should never be called
      return 0;
   }

   StrandIndexType nExtendedStrands = 0;
   if (m_NumPermStrandsType == pgsTypes::sdtDirectRowInput)
   {
      CStrandRowCollection::const_iterator rowIter(m_StrandRows.begin());
      CStrandRowCollection::const_iterator rowIterEnd(m_StrandRows.end());
      for (; rowIter != rowIterEnd; rowIter++)
      {
         const CStrandRow& row = *rowIter;
         if (row.m_StrandType == strandType && row.m_bIsExtendedStrand[endType])
         {
            nExtendedStrands += row.m_nStrands;
         }
      }
   }
   else
   {
      nExtendedStrands = m_NextendedStrands[strandType][endType].size();
   }

   return nExtendedStrands;
}

// Resets all the prestressing put to default values
void CStrandData::ResetPrestressData()
{
   for ( Uint16 i = 0; i < 4; i++ )
   {
      m_Nstrands[i] = 0;
      m_Pjack[i] = 0;
      m_bPjackCalculated[i] = true;
      m_LastUserPjack[i] = 0;

      if (i<3)
      {
         m_Debond[i].clear();

         m_NextendedStrands[i][pgsTypes::metStart].clear();
         m_NextendedStrands[i][pgsTypes::metEnd].clear();
      }
   }

   ClearDirectFillData();

   m_TempStrandUsage    = pgsTypes::ttsPretensioned;
   m_bSymmetricDebond   = true;

   // convert to legacy since this is the only measurement that is sure to fit in the girder
   m_HsoEndMeasurement  = hsoLEGACY;
   m_HsoHpMeasurement   = hsoLEGACY;
   for ( int i = 0; i < 2; i++ )
   {
      m_HpOffsetAtEnd[i] = 0.0;
      m_HpOffsetAtHp[i]  = 0.0;
   }

   m_AdjustableStrandType = pgsTypes::asHarped;
}

void CStrandData::ClearDirectFillData()
{
   m_StraightStrandFill.clear();
   m_HarpedStrandFill.clear();
   m_TemporaryStrandFill.clear();
}

StrandIndexType CStrandData::GetDebondCount(pgsTypes::StrandType strandType,pgsTypes::MemberEndType endType,const GirderLibraryEntry* pGirderLibEntry) const
{
   if (strandType == pgsTypes::Permanent)
   {
      ATLASSERT(false); // should never be called
      return 0;
   }

   StrandIndexType nDebondedStrands = 0;
   if ( m_NumPermStrandsType == pgsTypes::sdtDirectRowInput)
   {
      CStrandRowCollection::const_iterator rowIter(m_StrandRows.begin());
      CStrandRowCollection::const_iterator rowIterEnd(m_StrandRows.end());
      for ( ; rowIter != rowIterEnd; rowIter++ )
      {
         const CStrandRow& row = *rowIter;
         if ( row.m_StrandType == strandType && row.m_bIsDebonded[endType] )
         {
            nDebondedStrands += row.m_nStrands;
         }
      }
   }
   else if (m_NumPermStrandsType == pgsTypes::sdtDirectStrandInput)
   {
      CStrandRowCollection::const_iterator rowIter(m_StrandRows.begin());
      CStrandRowCollection::const_iterator rowIterEnd(m_StrandRows.end());
      for (; rowIter != rowIterEnd; rowIter++)
      {
         const CStrandRow& row = *rowIter;
         if (row.m_StrandType == strandType && row.m_bIsDebonded[endType])
         {
            nDebondedStrands++;
         }
      }
   }
   else
   {
      ATLASSERT( m_NumPermStrandsType == pgsTypes::sdtTotal || m_NumPermStrandsType == pgsTypes::sdtStraightHarped || m_NumPermStrandsType == pgsTypes::sdtDirectSelection );

      for ( const auto& debond_info : m_Debond[strandType])
      {
         if (debond_info.strandTypeGridIdx != INVALID_INDEX )
         {
            if ( strandType == pgsTypes::Straight )
            {
               Float64 Xstart, Ystart, Xend, Yend;
               bool bCanDebond;
               pGirderLibEntry->GetStraightStrandCoordinates(debond_info.strandTypeGridIdx,&Xstart,&Ystart,&Xend,&Yend,&bCanDebond);
               ATLASSERT(bCanDebond == true);
               if ( !IsZero(Xstart) )
               {
                  nDebondedStrands += 2;
               }
               else
               {
                  nDebondedStrands++;
               }
            }
            else
            {
               ATLASSERT(false); // only straight strands are supported
            }
         }
      }
   }

   return nDebondedStrands;
}

void CStrandData::SetDebonding(pgsTypes::StrandType strandType,const std::vector<CDebondData>& vDebond)
{
   ATLASSERT(strandType != pgsTypes::Permanent);
   m_Debond[strandType] = vDebond;
}

std::vector<CDebondData> CStrandData::GetDebonding(pgsTypes::StrandType strandType) const
{
   ATLASSERT(strandType != pgsTypes::Permanent);
   if (IsDirectStrandModel(m_NumPermStrandsType))
   {
      std::vector<CDebondData> vDebond;
      IndexType idx = 0;
      for (const auto& strand_row : m_StrandRows)
      {
         if (strand_row.m_StrandType != strandType)
            continue;

         if (strand_row.m_bIsDebonded[pgsTypes::metStart] || strand_row.m_bIsDebonded[pgsTypes::metEnd])
         {
            CDebondData debond_data;
            debond_data.strandTypeGridIdx = idx;
            debond_data.Length = strand_row.m_DebondLength;
            vDebond.push_back(debond_data);
         }
         idx++;
      }
      return vDebond;
   }
   else
   {
      return m_Debond[strandType];
   }
}

bool CStrandData::IsSymmetricDebond() const
{
   return m_bSymmetricDebond;
}

void CStrandData::IsSymmetricDebond(bool bIsSymmetric)
{
   m_bSymmetricDebond = bIsSymmetric;
}

bool CStrandData::IsDebonded(pgsTypes::StrandType strandType,GridIndexType gridIdx,pgsTypes::MemberEndType endType,Float64* pLdebond) const
{
   *pLdebond = 0;
   auto found = std::find_if(m_Debond[strandType].begin(),m_Debond[strandType].end(),FindDebondByGridIndex(gridIdx));
   if ( found == m_Debond[strandType].end() )
   {
      return false;
   }

   const auto& debondData = *found;
   *pLdebond = debondData.Length[endType];
   return true;
}

void CStrandData::SetStrandMaterial(pgsTypes::StrandType strandType,const WBFL::Materials::PsStrand* pStrandMaterial)
{
   ATLASSERT(strandType != pgsTypes::Permanent);
   m_StrandMaterial[strandType] = pStrandMaterial;
}

const WBFL::Materials::PsStrand* CStrandData::GetStrandMaterial(pgsTypes::StrandType strandType) const
{
   ATLASSERT(strandType != pgsTypes::Permanent);
   return m_StrandMaterial[strandType];
}

void CStrandData::IsPjackCalculated(pgsTypes::StrandType strandType,bool bIsCalculated)
{
   m_bPjackCalculated[strandType] = bIsCalculated;
}

bool CStrandData::IsPjackCalculated(pgsTypes::StrandType strandType) const
{
   return m_bPjackCalculated[strandType];
}

void CStrandData::SetPjack(pgsTypes::StrandType strandType,Float64 Pjack)
{
   m_Pjack[strandType] = Pjack;
}

Float64 CStrandData::GetPjack(pgsTypes::StrandType strandType) const
{
   return m_Pjack[strandType];
}

namespace
{
   using Lengths = std::array<Float64, 2>; // use pgsTypes::MemberEndType

   Float64 GetUltimateForce(const CStrandData& strands, pgsTypes::StrandType type)
   {
      const auto* pMaterial = strands.GetStrandMaterial(type);
      return strands.GetStrandCount(type) * pMaterial->GetNominalArea() * pMaterial->GetUltimateStrength();
   }
}

void CStrandData::Validate(WBFL::System::ValidationReport& report) const
{
   auto checkForce = [&report](Float64 force, Float64 ultimate, const std::_tstring& strands)
   {
      if (!::InRange(0.0, force, ultimate))
      {
         report.AddError(_T("PGS.Strands.JackingForce"), std::_tstring(_T("The jacking force of the ")) + strands + _T(" strands must be from zero to their ultimate strength."), { {_T("force"), force}, {_T("ultimate"), ultimate} });
      }
   };

   const auto nStraight = GetStrandCount(pgsTypes::Straight);
   const auto nHarped = GetStrandCount(pgsTypes::Harped);

   if (m_NumPermStrandsType == pgsTypes::sdtTotal)
   {
      // one force is input for all the permanent strands
      if (0 < nStraight + nHarped && !IsPjackCalculated(pgsTypes::Permanent))
      {
         checkForce(GetPjack(pgsTypes::Straight) + GetPjack(pgsTypes::Harped), GetUltimateForce(*this, pgsTypes::Straight) + GetUltimateForce(*this, pgsTypes::Harped), _T("permanent"));
      }
   }
   else
   {
      if (0 < nStraight && !IsPjackCalculated(pgsTypes::Straight)) checkForce(GetPjack(pgsTypes::Straight), GetUltimateForce(*this, pgsTypes::Straight), _T("straight"));
      if (0 < nHarped && !IsPjackCalculated(pgsTypes::Harped)) checkForce(GetPjack(pgsTypes::Harped), GetUltimateForce(*this, pgsTypes::Harped), _T("harped"));
   }

   if (0 < GetStrandCount(pgsTypes::Temporary) && !IsPjackCalculated(pgsTypes::Temporary))
   {
      checkForce(GetPjack(pgsTypes::Temporary), GetUltimateForce(*this, pgsTypes::Temporary), _T("temporary"));
   }

   if (0 < nStraight && 0 < nHarped && !WBFL::LRFD::StrandPool::GetInstance()->CompareStrands(GetStrandMaterial(pgsTypes::Straight), GetStrandMaterial(pgsTypes::Harped)))
   {
      report.AddError(_T("PGS.Strands.SameGradeAndType"), _T("Straight and harped strands must be the same Grade (250, 270, 300) and Type (low relaxation or stress relieved)."));
   }
}

void CStrandData::ValidateLengths(Float64 segmentLength, WBFL::System::ValidationReport& report) const
{
   const bool isRowInput = m_NumPermStrandsType == pgsTypes::sdtDirectRowInput || m_NumPermStrandsType == pgsTypes::sdtDirectStrandInput;

   if (isRowInput && 0 < GetStrandCount(pgsTypes::Harped))
   {
      for (auto x : m_HarpPoint)
      {
         const auto location = x < 0 ? -x * segmentLength : x; // less than zero is a fraction of the segment length
         if (!::IsLE(location, segmentLength))
         {
            report.AddError(_T("PGS.Strands.HarpPoints"), _T("The harp points must be on the segment."), { {_T("location"), location}, {_T("length"), segmentLength} });
            break; // one message is enough
         }
      }
   }

   // a strand that is debonded over its whole length has no force
   std::vector<Lengths> debonding;
   if (isRowInput)
   {
      for (const auto& row : m_StrandRows)
      {
         debonding.push_back({ row.m_bIsDebonded[pgsTypes::metStart] ? row.m_DebondLength[pgsTypes::metStart] : 0.0, row.m_bIsDebonded[pgsTypes::metEnd] ? row.m_DebondLength[pgsTypes::metEnd] : 0.0 });
      }
   }
   else
   {
      for (auto type : { pgsTypes::Straight, pgsTypes::Harped, pgsTypes::Temporary })
      {
         for (const auto& debond : m_Debond[type])
         {
            // only the first length is used if debonding is symmetric
            debonding.push_back({ debond.Length[pgsTypes::metStart], debond.Length[m_bSymmetricDebond ? pgsTypes::metStart : pgsTypes::metEnd] });
         }
      }
   }

   for (const auto& [start, end] : debonding)
   {
      if (start < 0 || end < 0 || !::IsLT(start + end, segmentLength))
      {
         report.AddError(_T("PGS.Strands.DebondLength"), _T("The debond lengths of a strand must be zero or more, and together less than the length of the segment."), { {_T("start"), start}, {_T("end"), end}, {_T("length"), segmentLength} });
         break; // one message is enough
      }
   }
}

void CStrandData::SetLastUserPjack(pgsTypes::StrandType strandType,Float64 Pjack)
{
   m_LastUserPjack[strandType] = Pjack;
}

Float64 CStrandData::GetLastUserPjack(pgsTypes::StrandType strandType) const
{
   return m_LastUserPjack[strandType];
}

void CStrandData::SetHarpStrandOffsetMeasurementAtEnd(HarpedStrandOffsetType offsetType)
{
   m_HsoEndMeasurement = offsetType;
}

HarpedStrandOffsetType CStrandData::GetHarpStrandOffsetMeasurementAtEnd() const
{
   return m_HsoEndMeasurement;
}

void CStrandData::SetHarpStrandOffsetAtEnd(pgsTypes::MemberEndType endType,Float64 offset)
{
   m_HpOffsetAtEnd[endType] = offset;
}

Float64 CStrandData::GetHarpStrandOffsetAtEnd(pgsTypes::MemberEndType endType) const
{
   return m_HpOffsetAtEnd[endType];
}

void CStrandData::SetHarpStrandOffsetMeasurementAtHarpPoint(HarpedStrandOffsetType offsetType)
{
   m_HsoHpMeasurement = offsetType;
}

HarpedStrandOffsetType CStrandData::GetHarpStrandOffsetMeasurementAtHarpPoint() const
{
   return m_HsoHpMeasurement;
}

void CStrandData::SetHarpStrandOffsetAtHarpPoint(pgsTypes::MemberEndType endType,Float64 offset)
{
   m_HpOffsetAtHp[endType] = offset;
}

Float64 CStrandData::GetHarpStrandOffsetAtHarpPoint(pgsTypes::MemberEndType endType) const
{
   return m_HpOffsetAtHp[endType];
}

void CStrandData::SetTemporaryStrandUsage(pgsTypes::TTSUsage ttsUsage)
{
   m_TempStrandUsage = ttsUsage;
}

pgsTypes::TTSUsage CStrandData::GetTemporaryStrandUsage() const
{
   return m_TempStrandUsage;
}

void CStrandData::SetStrandDefinitionType(pgsTypes::StrandDefinitionType permStrandsType)
{
   m_NumPermStrandsType = permStrandsType;
}

pgsTypes::StrandDefinitionType CStrandData::GetStrandDefinitionType() const
{
   return m_NumPermStrandsType;
}

////////////////////////// PROTECTED  ///////////////////////////////////////

StrandIndexType CStrandData::ProcessDirectFillData(const CDirectStrandFillCollection& rInCollection, CDirectStrandFillCollection& rLocalCollection)
{
   // Clear out old data and make room for new. Dont put any invalid data into collection
   rLocalCollection.clear();
   rLocalCollection.reserve(rInCollection.size());

   StrandIndexType ns(0);
   for(const auto& fillInfo : rInCollection)
   {
      ATLASSERT(fillInfo.permStrandGridIdx != INVALID_INDEX);

      StrandIndexType n = fillInfo.numFilled;
      if (n==1 || n==2)
      {
         rLocalCollection.AddFill(fillInfo);

         ns += n;
      }
      else
      {
         ATLASSERT(false); // is there a new valid fill value?
      }
   }

   return ns;
}

void CStrandData::ProcessStrandRowData()
{
   std::array<StrandIndexType,3> nStrands = {0,0,0};

   GridIndexType rowStartGridIdx = 0; // strand strand grid index for the first grid point in the current strand row

   // reset the vectors
   for ( int i = 0; i < 3; i++ )
   {
      pgsTypes::StrandType strandType = (pgsTypes::StrandType)i;
      m_Debond[strandType].clear();
      m_NextendedStrands[strandType][pgsTypes::metStart].clear();
      m_NextendedStrands[strandType][pgsTypes::metEnd].clear();
   }

   std::sort(m_StrandRows.begin(),m_StrandRows.end()); // must be in sorted order so we work with each strand type one at a time

   pgsTypes::StrandType lastStrandType = pgsTypes::Permanent; // not valid for this case so it is a good one to start with
   for ( auto& strandRow : m_StrandRows)
   {
      if (lastStrandType != strandRow.m_StrandType)
      {
         // strand type changed so we are on to a new grid... reset rowStartGridIdx
         rowStartGridIdx = 0;
         lastStrandType = strandRow.m_StrandType;
      }

      GridIndexType nRowGridPoints = strandRow.m_nStrands / 2; // # grid points in this row

      if (m_NumPermStrandsType == pgsTypes::sdtDirectStrandInput)
      {
         nRowGridPoints = 1;
      }

      for (GridIndexType rowGridIdx = 0; rowGridIdx < nRowGridPoints; rowGridIdx++)
      {
         GridIndexType gridIdx = rowStartGridIdx + rowGridIdx; // global grid point index

         // extended strands
         for (int i = 0; i < 2; i++)
         {
            pgsTypes::MemberEndType end = (pgsTypes::MemberEndType)(i);
            if (strandRow.m_bIsExtendedStrand[end])
            {
               ATLASSERT(strandRow.m_StrandType != pgsTypes::Temporary); // extended strands can't be temporary
               ATLASSERT(!strandRow.m_bIsDebonded[end]); // extended strands can't be debonded

               m_NextendedStrands[strandRow.m_StrandType][end].push_back(gridIdx);
            } // end if strand extension
         }

         // debonded strands
         if ( (strandRow.m_bIsDebonded[pgsTypes::metStart] && !IsZero(strandRow.m_DebondLength[pgsTypes::metStart])) || 
              (strandRow.m_bIsDebonded[pgsTypes::metEnd]   && !IsZero(strandRow.m_DebondLength[pgsTypes::metEnd])) )
         {
            CDebondData debondData;
            debondData.needsConversion = false;
            debondData.strandTypeGridIdx = gridIdx;

            for (int i = 0; i < 2; i++)
            {
               pgsTypes::MemberEndType end = (pgsTypes::MemberEndType)(i);
               if (strandRow.m_bIsDebonded[end])
               {
                  ATLASSERT(!strandRow.m_bIsExtendedStrand[end]); // debonded strands can't be extended
                  debondData.Length[end] = strandRow.m_DebondLength[end];
               }
               else
               {
                  debondData.Length[end] = 0;
               }
            }

            m_Debond[strandRow.m_StrandType].push_back(debondData);
         } // end if debond
      } // next grid point

      rowStartGridIdx += nRowGridPoints;
      nStrands[strandRow.m_StrandType] += strandRow.m_nStrands;
   } // next strand row

   m_Nstrands[pgsTypes::Straight]  = nStrands[pgsTypes::Straight];
   m_Nstrands[pgsTypes::Harped]    = nStrands[pgsTypes::Harped];
   m_Nstrands[pgsTypes::Temporary] = nStrands[pgsTypes::Temporary];
   m_Nstrands[pgsTypes::Permanent] = nStrands[pgsTypes::Straight] + nStrands[pgsTypes::Harped];
}

#if defined _DEBUG
void CStrandData::AssertValid()
{
   const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();

   // permanent strands must be the same grade and type
   // which implies strands all have same properties (such as ultimate and yield strands and modulus of elasticity)
   // this assumption of them being all the same is inherent throughout the software
   ATLASSERT(pPool->CompareStrands(m_StrandMaterial[pgsTypes::Straight], m_StrandMaterial[pgsTypes::Harped]));
   //ATLASSERT(pPool->CompareStrands(m_StrandMaterial[pgsTypes::Straight], m_StrandMaterial[pgsTypes::Temporary]));
   //ATLASSERT(pPool->CompareStrands(m_StrandMaterial[pgsTypes::Harped], m_StrandMaterial[pgsTypes::Temporary]));
}
#endif
