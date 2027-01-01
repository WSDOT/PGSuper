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
#include <PsgLib\RailingSystem.h>
#include <Materials/SimpleConcrete.h>


/****************************************************************************
CLASS
   CRailingSystem
****************************************************************************/


CRailingSystem::CRailingSystem()
{
   strExteriorRailing = _T("");
   strInteriorRailing = _T("");

   pExteriorRailing = nullptr;
   pInteriorRailing = nullptr;

   bUseSidewalk = false;
   bUseInteriorRailing = false;

   bBarriersOnTopOfSidewalk = false;
   bSidewalkStructurallyContinuous = false;

   Width      = WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Feet);
   LeftDepth  = WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Inch);
   RightDepth = WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Inch);

   Concrete.Type    = pgsTypes::Normal;
   Concrete.bHasInitial     = false;
   Concrete.Fci             = -99999; // not used
   Concrete.Eci             = -99999; // not used
   Concrete.bUserEci        = false;  // not used
   Concrete.Fc              = WBFL::Units::ConvertToSysUnits(4.0,WBFL::Units::Measure::KSI);
   Concrete.Ec              = 0;
   Concrete.bUserEc         = false;
   Concrete.StrengthDensity = WBFL::Units::ConvertToSysUnits(155.0,WBFL::Units::Measure::LbmPerFeet3);
   Concrete.WeightDensity   = WBFL::Units::ConvertToSysUnits(155.0,WBFL::Units::Measure::LbmPerFeet3);
   Concrete.MaxAggregateSize= WBFL::Units::ConvertToSysUnits(0.75,WBFL::Units::Measure::Inch);
   Concrete.EcK1            = 1.0;
   Concrete.EcK2            = 1.0;
   Concrete.CreepK1         = 1.0;
   Concrete.CreepK2         = 1.0;
   Concrete.ShrinkageK1     = 1.0;
   Concrete.ShrinkageK2     = 1.0;
   Concrete.bHasFct         = false;
   Concrete.Fct             = 0.0;

   Concrete.bACIUserParameters = false;
   Concrete.A                  = WBFL::Units::ConvertToSysUnits(4.0,WBFL::Units::Measure::Day);
   Concrete.B                  = 0.85;
   Concrete.CureMethod         = pgsTypes::Moist;
   Concrete.ACI209CementType   = pgsTypes::TypeI;

   Concrete.CEBFIPCementType   = pgsTypes::N;
}

bool CRailingSystem::operator == (const CRailingSystem& rOther) const
{
   if ( strExteriorRailing != rOther.strExteriorRailing )
   {
      return false;
   }

   if ( bUseSidewalk != rOther.bUseSidewalk )
   {
      return false;
   }

   if ( bUseSidewalk )
   {
      if ( !IsEqual(Width,rOther.Width) )
      {
         return false;
      }

      if ( !IsEqual(LeftDepth,rOther.LeftDepth) )
      {
         return false;
      }

      if ( !IsEqual(RightDepth,rOther.RightDepth) )
      {
         return false;
      }

      if ( bBarriersOnTopOfSidewalk != rOther.bBarriersOnTopOfSidewalk )
      {
         return false;
      }
   
      if ( bSidewalkStructurallyContinuous != rOther.bSidewalkStructurallyContinuous )
      {
         return false;
      }

      if ( bUseInteriorRailing != rOther.bUseInteriorRailing )
      {
         return false;
      }

      if ( bUseInteriorRailing )
      {
         if ( strInteriorRailing != rOther.strInteriorRailing )
         {
            return false;
         }
      }
   }

   if ( Concrete != rOther.Concrete )
   {
      return false;
   }


   return true;
}

bool CRailingSystem::operator != (const CRailingSystem& rOther) const
{
   return !operator==( rOther );
}

//======================== OPERATIONS =======================================
void CRailingSystem::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("RailingSystem"));
   Float64 version = pStrLoad->GetVersion();


   strExteriorRailing = WBFL::System::Read<std::_tstring>(pStrLoad, _T("ExteriorRailingName"));

   bUseSidewalk = WBFL::System::Read<bool>(pStrLoad, _T("Sidewalk"));

   if ( bUseSidewalk )
   {
      Width = WBFL::System::Read<Float64>(pStrLoad, _T("Width"));

      LeftDepth = WBFL::System::Read<Float64>(pStrLoad, _T("LeftDepth"));

      RightDepth = WBFL::System::Read<Float64>(pStrLoad, _T("RightDepth"));

      // added in version 2
      if (2 <= version)
      {

         bBarriersOnTopOfSidewalk = WBFL::System::Read<bool>(pStrLoad, _T("BarriersOnTopOfSidewalk"));

         bSidewalkStructurallyContinuous = WBFL::System::Read<bool>(pStrLoad, _T("SidewalkStrucallyContinuous"));
      }

      bUseInteriorRailing = WBFL::System::Read<bool>(pStrLoad, _T("InteriorRailing"));

      if ( bUseInteriorRailing )
      {
         strInteriorRailing = WBFL::System::Read<std::_tstring>(pStrLoad, _T("InteriorRailingName"));
      }
   }

   if ( 3 <= version && version < 5 )
   {
      // added in version 3
      if ( version == 3 )
      {
         Concrete.Fc = WBFL::System::Read<Float64>(pStrLoad, _T("fc"));

         Concrete.bUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

         if ( Concrete.bUserEc )
         {
            Concrete.Ec = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
         }

         Concrete.StrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

         Concrete.WeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

         Concrete.MaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggSize"));

         Concrete.EcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("K1"));
      }
      else
      {
         pStrLoad->BeginUnit(_T("Concrete"));

         Concrete.Type = (pgsTypes::ConcreteType)WBFL::LRFD::ConcreteUtil::GetTypeFromTypeName(WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type")).c_str());

         Concrete.Fc = WBFL::System::Read<Float64>(pStrLoad, _T("fc"));

         Concrete.bUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

         if ( Concrete.bUserEc )
         {
            Concrete.Ec = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
         }

         Concrete.StrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

         Concrete.WeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

         Concrete.MaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggSize"));

         Concrete.EcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK1"));

         Concrete.EcK2 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK2"));

         Concrete.CreepK1 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK1"));

         Concrete.CreepK2 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK2"));

         Concrete.ShrinkageK1 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK1"));

         Concrete.ShrinkageK2 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK2"));

         if ( Concrete.Type != pgsTypes::Normal )
         {
            Concrete.bHasFct = WBFL::System::Read<bool>(pStrLoad, _T("HasFct"));

            if ( Concrete.bHasFct )
            {
               Concrete.Fct = WBFL::System::Read<Float64>(pStrLoad, _T("Fct"));
            }
         }

         pStrLoad->EndUnit();
      }
   }
   else if ( 5 <= version )
   {
      // version 5 and later
      Concrete.Load(pStrLoad,pProgress);
   }

   pStrLoad->EndUnit();
}

void CRailingSystem::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("RailingSystem"),5.0);

   pStrSave->Property(_T("ExteriorRailingName"), strExteriorRailing.c_str());
   pStrSave->Property(_T("Sidewalk"), bUseSidewalk);
   if ( bUseSidewalk )
   {
      pStrSave->Property(_T("Width"), Width);
      pStrSave->Property(_T("LeftDepth"), LeftDepth);
      pStrSave->Property(_T("RightDepth"), RightDepth);

      // added in version 2
      pStrSave->Property(_T("BarriersOnTopOfSidewalk"), bBarriersOnTopOfSidewalk);
      pStrSave->Property(_T("SidewalkStrucallyContinuous"), bSidewalkStructurallyContinuous);


      pStrSave->Property(_T("InteriorRailing"), bUseInteriorRailing);
      if ( bUseInteriorRailing )
      {
         pStrSave->Property(_T("InteriorRailingName"), strInteriorRailing.c_str());
      }
   }

   // added in version 3, updated version 4, removed version 5, replaced with concrete object
   //pStrSave->BeginUnit(_T("Concrete"),1.0);
   //   pStrSave->Property(_T("Type"), WBFL::LRFD::ConcreteUtil::GetTypeName((WBFL::Materials::ConcreteType)ConcreteType,false).c_str());
   //   pStrSave->Property(_T("fc"), fc);
   //   pStrSave->Property(_T("UserEc"), bUserEc);
   //   if ( bUserEc )
   //      pStrSave->Property(_T("Ec"), Ec);

   //   pStrSave->Property(_T("StrengthDensity"), StrengthDensity);
   //   pStrSave->Property(_T("WeightDensity"), WeightDensity);
   //   pStrSave->Property(_T("MaxAggSize"), MaxAggSize);
   //   pStrSave->Property(_T("EcK1"), EcK1);
   //   pStrSave->Property(_T("EcK2"), EcK2);
   //   pStrSave->Property(_T("CreepK1"), CreepK1);
   //   pStrSave->Property(_T("CreepK2"), CreepK2);
   //   pStrSave->Property(_T("ShrinkageK1"), ShrinkageK1);
   //   pStrSave->Property(_T("ShrinkageK2"), ShrinkageK2);

   //   if ( ConcreteType != pgsTypes::Normal )
   //   {
   //      pStrSave->Property(_T("HasFct"), bHasFct);
   //      if ( bHasFct )
   //         pStrSave->Property(_T("Fct"), Fct);
   //   }
   //pStrSave->EndUnit();
   Concrete.Save(pStrSave,pProgress);

   pStrSave->EndUnit();
}
//======================== ACCESS     =======================================
const TrafficBarrierEntry* CRailingSystem::GetExteriorRailing() const
{
   return pExteriorRailing;
}

void CRailingSystem::SetExteriorRailing(const TrafficBarrierEntry* pRailing)
{
   pExteriorRailing = pRailing;
}

const TrafficBarrierEntry* CRailingSystem::GetInteriorRailing() const
{
   return pInteriorRailing;
}

void CRailingSystem::SetInteriorRailing(const TrafficBarrierEntry* pRailing)
{
   pInteriorRailing = pRailing;
}
