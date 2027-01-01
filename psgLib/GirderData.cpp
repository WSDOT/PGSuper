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

#include <PsgLib\GirderData.h>
#include <Units\Convert.h>
#include <StdIo.h>


#include <LRFD\StrandPool.h>
#include <System\Flags.h>


CGirderData::CGirderData()
{
   m_pLibraryEntry = nullptr;

   Condition = pgsTypes::cfGood;
   ConditionFactor = 1.0;

   m_bUsedShearData2 = false;
}  

CGirderData::~CGirderData()
{
}

bool CGirderData::operator==(const CGirderData& rOther) const
{
   if ( m_GirderName != rOther.m_GirderName )
   {
      return false;
   }

   if ( Strands != rOther.Strands )
   {
      return false;
   }

   if ( Material != rOther.Material )
   {
      return false;
   }

   if ( ShearData != rOther.ShearData )
   {
      return false;
   }

   if ( LongitudinalRebarData != rOther.LongitudinalRebarData )
   {
      return false;
   }

   if ( HandlingData != rOther.HandlingData )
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

int CGirderData::GetChangeType(const CGirderData& rOther) const
{
   int ct = ctNone;

   if (Strands != rOther.Strands)
   {
         WBFL::System::SetFlags(ct, ctPrestress);
   }

   for ( Uint16 i = 0; i < 3; i++ )
   {
      pgsTypes::StrandType strandType = (pgsTypes::StrandType)(i);
      if ( Strands.GetStrandMaterial(strandType) != rOther.Strands.GetStrandMaterial(strandType) )
      {
            WBFL::System::SetFlags(ct, ctStrand);
      }
   }

   if ( Material.Concrete != rOther.Material.Concrete )
   {
      WBFL::System::SetFlags(ct, ctConcrete);
   }

   if ( !IsEqual(HandlingData.LeftLiftPoint,  rOther.HandlingData.LeftLiftPoint) ||
        !IsEqual(HandlingData.RightLiftPoint, rOther.HandlingData.RightLiftPoint) )
   {
      WBFL::System::SetFlags(ct, ctLifting);
   }


   if ( !IsEqual(HandlingData.LeadingSupportPoint,  rOther.HandlingData.LeadingSupportPoint) ||
        !IsEqual(HandlingData.TrailingSupportPoint, rOther.HandlingData.TrailingSupportPoint) )
   {
      WBFL::System::SetFlags(ct, ctShipping);
   }

   if ( Condition != rOther.Condition || !IsEqual(ConditionFactor,rOther.ConditionFactor) )
   {
      WBFL::System::SetFlags(ct, ctCondition);
   }

   return ct;
}



bool CGirderData::operator!=(const CGirderData& rOther) const
{
   return !operator==(rOther);
}

void CGirderData::CopyPrestressingFrom(const CGirderData& rOther)
{
   Strands = rOther.Strands;
}

void CGirderData::CopyMaterialFrom(const CGirderData& rOther)
{
   Material = rOther.Material;
}


void CGirderData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress, 
                          Float64 fc,Float64 weightDensity,Float64 strengthDensity,Float64 maxAggSize)
{
   const bool bUnit = pStrLoad->BeginUnit(_T("GirderData"));

   Float64 version = pStrLoad->GetVersion();
   if ( 4 < version )
   {
       // added version 5
      m_GirderName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Girder"));
   }

   Float64 parentVersion = pStrLoad->GetParentVersion();

   Float64 strand_data_version;
   Strands.Load(pStrLoad,pProgress,&strand_data_version);

   if ( version < 3 )
   {
      // stored here for version == 1 or 2
      Material.Concrete.Fci = WBFL::System::Read<Float64>(pStrLoad, _T("Fci"));

      if (3.0 <= strand_data_version)
      {
         Material.Concrete.Fc = WBFL::System::Read<Float64>(pStrLoad, _T("Fc"));

         Material.Concrete.WeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

         Material.Concrete.StrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

         Material.Concrete.MaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggregateSize"));

      }
      else
      {
         Material.Concrete.Fc               = fc;
         Material.Concrete.WeightDensity    = weightDensity;
         Material.Concrete.StrengthDensity  = strengthDensity;
         Material.Concrete.MaxAggregateSize = maxAggSize;
      }

      if ( 4 <= strand_data_version )
      {
         Material.Concrete.EcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("K1"));
      }

      if ( 7 <= strand_data_version )
      {
         Material.Concrete.bUserEci = WBFL::System::Read<bool>(pStrLoad, _T("UserEci"));

         Material.Concrete.Eci = WBFL::System::Read<Float64>(pStrLoad, _T("Eci"));

         Material.Concrete.bUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

         Material.Concrete.Ec = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
      }

      pStrLoad->EndUnit(); // ends StrandData unit
   }

   if ( 2.0 < version )
   {
      // Don't load with the Concrete object. It has a different data structure.
      // Load the data from this old format and then populate the Concrete object with data.
      pStrLoad->BeginUnit(_T("Concrete"));

      Material.Concrete.Type = (pgsTypes::ConcreteType)WBFL::LRFD::ConcreteUtil::GetTypeFromTypeName(WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type")).c_str());

      Material.Concrete.Fci = WBFL::System::Read<Float64>(pStrLoad, _T("Fci"));

      Material.Concrete.Fc = WBFL::System::Read<Float64>(pStrLoad, _T("Fc"));

      Material.Concrete.WeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

      Material.Concrete.StrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

      Material.Concrete.MaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggregateSize"));

      Material.Concrete.EcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK1"));

      Material.Concrete.EcK2 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK2"));

      Material.Concrete.CreepK1 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK1"));

      Material.Concrete.CreepK2 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK2"));

      Material.Concrete.ShrinkageK1 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK1"));

      Material.Concrete.ShrinkageK2 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK2"));

      Material.Concrete.bUserEci = WBFL::System::Read<bool>(pStrLoad, _T("UserEci"));
      
      if ( Material.Concrete.bUserEci )
      {
         Material.Concrete.Eci = WBFL::System::Read<Float64>(pStrLoad, _T("Eci"));
      }

      Material.Concrete.bUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

      if ( Material.Concrete.bUserEc )
      {
         Material.Concrete.Ec = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
      }

      if ( Material.Concrete.Type != pgsTypes::Normal )
      {
         Material.Concrete.bHasFct = WBFL::System::Read<bool>(pStrLoad, _T("HasFct"));

         if ( Material.Concrete.bHasFct )
         {
            Material.Concrete.Fct = WBFL::System::Read<Float64>(pStrLoad, _T("Fct"));
         }
      }


      pStrLoad->EndUnit(); // Concrete
   }

   if ( 1.0 < version ) 
   {
      if ( version < 4 )
      {
         ShearData.Load(pStrLoad);
         m_bUsedShearData2 = false;
      }
      else
      {
         ShearData2.Load(pStrLoad);
         m_bUsedShearData2 = true;
      }
      LongitudinalRebarData.Load(pStrLoad,pProgress);
      HandlingData.Load(pStrLoad,pProgress);
   }

   if ( pStrLoad->BeginUnit(_T("Condition")) )
   {
      Condition = (pgsTypes::ConditionFactorType)(WBFL::System::Read<Int32>(pStrLoad, _T("ConditionFactorType")));

      ConditionFactor = WBFL::System::Read<Float64>(pStrLoad, _T("ConditionFactor"));
   
      pStrLoad->EndUnit();
   }

   if ( bUnit )
   {
      pStrLoad->EndUnit(); // GirderData
   }
}

void CGirderData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   ATLASSERT(false); // should never get here in PGSuper version 3 (PGSplice)

   pStrSave->BeginUnit(_T("GirderData"),5.0);

   pStrSave->Property(_T("Girder"), m_GirderName.c_str()); // added version 5

   Strands.Save(pStrSave,pProgress);

   // Moved here with version 3 of parent data block
   Material.Concrete.Save(pStrSave,pProgress);

   ShearData.Save(pStrSave);
   LongitudinalRebarData.Save(pStrSave,pProgress);
   HandlingData.Save(pStrSave,pProgress);

   pStrSave->BeginUnit(_T("Condition"),1.0);
   pStrSave->Property(_T("ConditionFactorType"), Condition);
   pStrSave->Property(_T("ConditionFactor"), ConditionFactor);
   pStrSave->EndUnit();

   pStrSave->EndUnit(); // GirderData
}

void CGirderData::SetGirderName(LPCTSTR strName)
{
   if ( m_GirderName != strName )
   {
      Strands.ResetPrestressData();
   }

   m_GirderName = strName;
}

LPCTSTR CGirderData::GetGirderName() const
{
   return m_GirderName.c_str();
}

void CGirderData::SetGirderLibraryEntry(const GirderLibraryEntry* pEntry)
{
   m_pLibraryEntry = pEntry;
}

const GirderLibraryEntry* CGirderData::GetGirderLibraryEntry() const
{
   return m_pLibraryEntry;
}
