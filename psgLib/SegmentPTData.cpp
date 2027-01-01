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
#include "DefaultDuctName.h"
#include <PsgLib\SegmentPTData.h>
#include <LRFD\StrandPool.h>
#include <IFace\Project.h>


CSegmentDuctData::CSegmentDuctData()
{
   m_pPTData = nullptr;
   m_pSegment = nullptr;

   Name = GetDefaultDuctName();

   pDuctLibEntry = nullptr;

   nStrands = 0;
   bPjCalc = true;
   Pj = 0.0;
   LastUserPj = 0.0;

   DuctGeometryType = Parabolic;
   JackingEnd = pgsTypes::jeStart;

   DuctPoint[Left].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Left].second = pgsTypes::TopFace;

   DuctPoint[Middle].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Middle].second = pgsTypes::BottomFace;

   DuctPoint[Right].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Right].second = pgsTypes::TopFace;
}

CSegmentDuctData::CSegmentDuctData(const CPrecastSegmentData* pSegment)
{
   m_pPTData = nullptr;

   Name = GetDefaultDuctName();

   pDuctLibEntry = nullptr;

   nStrands = 0;
   bPjCalc = true;
   Pj = 0.0;
   LastUserPj = 0.0;

   DuctGeometryType = Parabolic;
   JackingEnd = pgsTypes::jeStart;

   DuctPoint[Left].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Left].second = pgsTypes::TopFace;

   DuctPoint[Middle].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Middle].second = pgsTypes::BottomFace;

   DuctPoint[Right].first = WBFL::Units::ConvertToSysUnits(2.0, WBFL::Units::Measure::Inch);
   DuctPoint[Right].second = pgsTypes::TopFace;

   Init(pSegment);
}

void CSegmentDuctData::SetSegment(const CPrecastSegmentData* pSegment)
{
   m_pSegment = pSegment;
}

const CPrecastSegmentData* CSegmentDuctData::GetSegment() const
{
   return m_pSegment;
}

void CSegmentDuctData::Init(const CPrecastSegmentData* pSegment)
{
}

bool CSegmentDuctData::operator==(const CSegmentDuctData& rOther) const
{
   if (Name != rOther.Name)
   {
      return false;
   }

   if (nStrands != rOther.nStrands)
   {
      return false;
   }

   if (bPjCalc != rOther.bPjCalc)
   {
      return false;
   }

   if (!IsEqual(Pj, rOther.Pj))
   {
      return false;
   }

   if (DuctGeometryType != rOther.DuctGeometryType)
   {
      return false;
   }

   if (JackingEnd != rOther.JackingEnd)
   {
      return false;
   }

   if (!IsEqual(DuctPoint[Left].first, rOther.DuctPoint[Left].first))
   {
      return false;
   }

   if (DuctPoint[Left].second != rOther.DuctPoint[Left].second)
   {
      return false;
   }

   if (!IsEqual(DuctPoint[Right].first, rOther.DuctPoint[Right].first))
   {
      return false;
   }

   if (DuctPoint[Right].second != rOther.DuctPoint[Right].second)
   {
      return false;
   }

   if (DuctGeometryType != rOther.DuctGeometryType)
   {
      return false;
   }

   if (DuctGeometryType == Parabolic)
   {
      if (!IsEqual(DuctPoint[Middle].first, rOther.DuctPoint[Middle].first))
      {
         return false;
      }

      if (DuctPoint[Middle].second != rOther.DuctPoint[Middle].second)
      {
         return false;
      }
   }

   return true;
}

void CSegmentDuctData::Load(WBFL::System::IStructuredLoad* pStrLoad, std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Duct"));

   Float64 version = pStrLoad->GetVersion();

   Name = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Name"));

   nStrands = WBFL::System::ReadCount(pStrLoad, _T("NumStrands"), WBFL::System::MaxCount);

   bPjCalc = WBFL::System::Read<bool>(pStrLoad, _T("CalcPj"));

   Pj = WBFL::System::Read<Float64>(pStrLoad, _T("Pj"));
   LastUserPj = Pj;

   if(1 < version)
   {
      // added in version 2
      LastUserPj = WBFL::System::Read<Float64>(pStrLoad, _T("LastUserPj"));
   }

   const auto stressingEndValue = WBFL::System::Read<std::_tstring>(pStrLoad, _T("StressingEnd"));
   if (stressingEndValue == _T("Left"))
   {
      JackingEnd = pgsTypes::jeStart;
   }
   else if (stressingEndValue == _T("Right"))
   {
      JackingEnd = pgsTypes::jeEnd;
   }
   else
   {
      JackingEnd = pgsTypes::jeBoth;
   }

   const auto ductShapeValue = WBFL::System::Read<std::_tstring>(pStrLoad, _T("DuctShape"));
   if (ductShapeValue == _T("Linear"))
   {
      DuctGeometryType = Linear;
   }
   else
   {
      ATLASSERT(ductShapeValue == _T("Parabolic"));
      DuctGeometryType = Parabolic;
   }

   if (DuctGeometryType == Linear)
   {
      DuctPoint[Left].first = WBFL::System::Read<Float64>(pStrLoad, _T("Y_Left"));

      DuctPoint[Left].second = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("Y_Left_Datum")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);

      DuctPoint[Right].first = WBFL::System::Read<Float64>(pStrLoad, _T("Y_Right"));

      DuctPoint[Right].second = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("Y_Right_Datum")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);
   }
   else
   {
      DuctPoint[Left].first = WBFL::System::Read<Float64>(pStrLoad, _T("Y_Left"));

      DuctPoint[Left].second = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("Y_Left_Datum")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);

      DuctPoint[Middle].first = WBFL::System::Read<Float64>(pStrLoad, _T("Y_Middle"));

      DuctPoint[Middle].second = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("Y_Middle_Datum")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);

      DuctPoint[Right].first = WBFL::System::Read<Float64>(pStrLoad, _T("Y_Right"));

      DuctPoint[Right].second = (WBFL::System::Read<std::_tstring>(pStrLoad, _T("Y_Right_Datum")) == _T("Top") ? pgsTypes::TopFace : pgsTypes::BottomFace);
   }

   pStrLoad->EndUnit();
}

void CSegmentDuctData::Save(WBFL::System::IStructuredSave* pStrSave, std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("Duct"), 2.0);
   pStrSave->Property(_T("Name"), Name.c_str());
   pStrSave->Property(_T("NumStrands"), nStrands);
   pStrSave->Property(_T("CalcPj"), bPjCalc);
   pStrSave->Property(_T("Pj"), Pj);
   pStrSave->Property(_T("LastUserPj"), LastUserPj); // added in version 2
   pStrSave->Property(_T("StressingEnd"), JackingEnd == pgsTypes::jeStart ? _T("Left") : (JackingEnd == pgsTypes::jeEnd ? _T("Right") : _T("Both")));
   pStrSave->Property(_T("DuctShape"), DuctGeometryType == Linear ? _T("Linear") : _T("Parabolic"));
   if (DuctGeometryType == Linear)
   {
      pStrSave->Property(_T("Y_Left"), DuctPoint[Left].first);
      pStrSave->Property(_T("Y_Left_Datum"), DuctPoint[Left].second == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));
      pStrSave->Property(_T("Y_Right"), DuctPoint[Right].first);
      pStrSave->Property(_T("Y_Right_Datum"), DuctPoint[Right].second == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));
   }
   else
   {
      pStrSave->Property(_T("Y_Left"), DuctPoint[Left].first);
      pStrSave->Property(_T("Y_Left_Datum"), DuctPoint[Left].second == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));
      pStrSave->Property(_T("Y_Middle"), DuctPoint[Middle].first);
      pStrSave->Property(_T("Y_Middle_Datum"), DuctPoint[Middle].second == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));
      pStrSave->Property(_T("Y_Right"), DuctPoint[Right].first);
      pStrSave->Property(_T("Y_Right_Datum"), DuctPoint[Right].second == pgsTypes::TopFace ? _T("Top") : _T("Bottom"));
   }
   pStrSave->EndUnit();
}

void CSegmentDuctData::MakeCopy(const CSegmentDuctData& rOther)
{
   Name = rOther.Name;
   pDuctLibEntry = rOther.pDuctLibEntry;

   nStrands = rOther.nStrands;
   bPjCalc = rOther.bPjCalc;
   Pj = rOther.Pj;
   LastUserPj = rOther.LastUserPj;

   DuctGeometryType = rOther.DuctGeometryType;
   DuctPoint = rOther.DuctPoint;

   JackingEnd = rOther.JackingEnd;
}

void CSegmentDuctData::MakeAssignment(const CSegmentDuctData& rOther)
{
   MakeCopy(rOther);
}

////////////////////////////////////////////////////////
////////////////////////////////////////////////////////
////////////////////////////////////////////////////////

CSegmentPTData::CSegmentPTData()
{
   m_pSegment = nullptr;
   m_pStrand = WBFL::LRFD::StrandPool::GetInstance()->FindStrand(WBFL::Materials::PsStrand::Grade::Gr1860, 
                                                        WBFL::Materials::PsStrand::Type::LowRelaxation, 
                                                        WBFL::Materials::PsStrand::Coating::None, 
                                                        WBFL::Materials::PsStrand::Size::D1524);

   DuctType = pgsTypes::dtMetal;
   InstallationType = pgsTypes::sitPush;
   InstallationEvent = pgsTypes::sptetRelease;
}

CSegmentPTData::CSegmentPTData(const CSegmentPTData& other)
{
   m_pSegment = nullptr;
   MakeCopy(other);
}

CSegmentPTData::~CSegmentPTData()
{
}

CSegmentPTData& CSegmentPTData::operator = (const CSegmentPTData& rOther)
{
   if (this != &rOther)
   {
      MakeAssignment(rOther);
   }
   return *this;
}

bool CSegmentPTData::operator==(const CSegmentPTData& rOther) const
{
   if (DuctType != rOther.DuctType)
   {
      return false;
   }

   if (InstallationType != rOther.InstallationType)
   {
      return false;
   }
   
   if (InstallationEvent != rOther.InstallationEvent)
   {
      return false;
   }

   if (m_pStrand != rOther.m_pStrand)
   {
      return false;
   }

   if (m_Ducts != rOther.m_Ducts)
   {
      return false;
   }

   return true;
}

bool CSegmentPTData::operator!=(const CSegmentPTData& rOther) const
{
   return !operator==(rOther);
}

void CSegmentPTData::SetSegment(CPrecastSegmentData* pSegment)
{
   m_pSegment = pSegment;
   for (auto& duct : m_Ducts)
   {
      duct.SetSegment(pSegment);
   }
}

CPrecastSegmentData* CSegmentPTData::GetSegment()
{
   return m_pSegment;
}

const CPrecastSegmentData* CSegmentPTData::GetSegment() const
{
   return m_pSegment;
}

void CSegmentPTData::AddDuct(CSegmentDuctData& duct)
{
   duct.m_pPTData = this;
   duct.Init(m_pSegment);
   m_Ducts.push_back(duct);
}

DuctIndexType CSegmentPTData::GetDuctCount() const
{
   return m_Ducts.size();
}

CSegmentDuctData* CSegmentPTData::GetDuct(DuctIndexType ductIdx)
{
   return &m_Ducts[ductIdx];
}

const CSegmentDuctData* CSegmentPTData::GetDuct(DuctIndexType ductIdx) const
{
   return &m_Ducts[ductIdx];
}

void CSegmentPTData::SetDucts(const std::vector<CSegmentDuctData>& ducts)
{
   m_Ducts = ducts;
}

const std::vector<CSegmentDuctData>& CSegmentPTData::GetDucts() const
{
   return m_Ducts;
}

void CSegmentPTData::RemoveDuct(DuctIndexType ductIdx)
{
   m_Ducts.erase(m_Ducts.begin() + ductIdx);
}

void CSegmentPTData::RemoveDucts()
{
   m_Ducts.clear();
}

StrandIndexType CSegmentPTData::GetStrandCount(DuctIndexType ductIdx) const
{
   return m_Ducts[ductIdx].nStrands;
}

Float64 CSegmentPTData::GetPjack(DuctIndexType ductIdx) const
{
   if (m_Ducts[ductIdx].bPjCalc)
   {
      return m_Ducts[ductIdx].Pj;
   }
   else
   {
      return m_Ducts[ductIdx].LastUserPj;
   }
}

void CSegmentPTData::Load(WBFL::System::IStructuredLoad* pStrLoad, std::shared_ptr<IEAFProgress> pProgress)
{
   ATLASSERT(m_pSegment != nullptr);

   WBFL::System::BeginRequiredUnit(pStrLoad, _T("SegmentPTData"));

   DuctType = (pgsTypes::DuctType)(WBFL::System::Read<Int32>(pStrLoad, _T("DuctType")));

   InstallationType = (pgsTypes::StrandInstallationType)(WBFL::System::Read<Int32>(pStrLoad, _T("InstallationType")));

   InstallationEvent = (pgsTypes::SegmentPTEventType)(WBFL::System::Read<Int32>(pStrLoad, _T("InstallationEvent")));

   const auto tendonMaterialKeyValue = WBFL::System::Read<Int32>(pStrLoad, _T("TendonMaterialKey"));
   const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();
   Int32 key = tendonMaterialKeyValue;
   m_pStrand = WBFL::System::RequireFound(pPool->FindStrand(key), _T("strand material"));

   DuctIndexType nDucts = WBFL::System::ReadCount(pStrLoad, _T("DuctCount"), WBFL::System::MaxCount);
   m_Ducts.clear();
   for (DuctIndexType ductIdx = 0; ductIdx < nDucts; ductIdx++)
   {
      CSegmentDuctData duct(m_pSegment);
      duct.Load(pStrLoad, pProgress);
      m_Ducts.push_back(duct);
   }


   pStrLoad->EndUnit();
}

void CSegmentPTData::Save(WBFL::System::IStructuredSave* pStrSave, std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("SegmentPTData"), 1.0);
   pStrSave->Property(_T("DuctType"), DuctType);
   pStrSave->Property(_T("InstallationType"), InstallationType);
   pStrSave->Property(_T("InstallationEvent"), InstallationEvent);
   const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();

   auto key = pPool->GetStrandKey(m_pStrand);
   pStrSave->Property(_T("TendonMaterialKey"), key);

   pStrSave->Property(_T("DuctCount"), m_Ducts.size());
   for (auto& duct : m_Ducts)
   {
      duct.Save(pStrSave, pProgress);
   }

   pStrSave->EndUnit();
}

void CSegmentPTData::MakeCopy(const CSegmentPTData& rOther)
{
   DuctType = rOther.DuctType;
   InstallationType = rOther.InstallationType;
   InstallationEvent = rOther.InstallationEvent;

   m_Ducts = rOther.m_Ducts;

   m_pStrand = rOther.m_pStrand;
}

void CSegmentPTData::MakeAssignment(const CSegmentPTData& rOther)
{
   MakeCopy(rOther);
}

#if defined _DEBUG
void CSegmentPTData::AssertValid()
{

}
#endif
