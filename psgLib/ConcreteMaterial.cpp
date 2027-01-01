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
#include <PsgLib\ConcreteMaterial.h>
#include <Units\Convert.h>

#include <StdIo.h>

#include <System/InputRules.h>
#include <Materials/SimpleConcrete.h>
#include <Materials/ACI209Concrete.h>
#include <Materials/CEBFIPConcrete.h>

/****************************************************************************
CLASS
   CConcreteMaterial
****************************************************************************/

// Make conversions static so they are only done once
static const Float64 gs_Fci    = WBFL::Units::ConvertToSysUnits( 4.0, WBFL::Units::Measure::KSI );
static const Float64 gs_Fc     = WBFL::Units::ConvertToSysUnits(5.0,WBFL::Units::Measure::KSI);
static const Float64 gs_StrengthDensity = WBFL::Units::ConvertToSysUnits(160.,WBFL::Units::Measure::LbfPerFeet3);
static const Float64 gs_WeightDensity = gs_StrengthDensity;
static const Float64 gs_MaxAggregateSize = WBFL::Units::ConvertToSysUnits(0.75,WBFL::Units::Measure::Inch);
static const Float64 gs_Eci = WBFL::Units::ConvertToSysUnits(4200., WBFL::Units::Measure::KSI);
static const Float64 gs_MinFcPCIUHPC = WBFL::Units::ConvertToSysUnits(17.4, WBFL::Units::Measure::KSI);
static const Float64 gs_MinFcUHPC = WBFL::Units::ConvertToSysUnits(18.0, WBFL::Units::Measure::KSI);
static const Float64 gs_Ec = WBFL::Units::ConvertToSysUnits(4700., WBFL::Units::Measure::KSI);

namespace
{
   constexpr Float64 FinalAge = 28; // days

   // Ages that differ by less than this are the same. The ages found in old files (FindFitAges) aren't exact.
   bool IsSameAge(Float64 a, Float64 b) { return fabs(a - b) <= 0.01 * Max(a, b); }

   // Fci/Fc on the curve of ACI 209R-92 Eq. 2-1. A in days
   Float64 GetACIRatio(Float64 age, Float64 A, Float64 B) { return age / (A + B * age); }

   // Fci/Fc on the curve of CEB-FIP Eq. 2.1-54
   Float64 GetCEBFIPRatio(Float64 age, Float64 S) { return exp(S * (1 - sqrt(FinalAge / age))); }

   bool CanBeFitted(Float64 ratio, Float64 age) { return 0 < ratio && ratio <= 1 && 0 < age && age < FinalAge; }

   bool FitACI(Float64 ratio, Float64 age, Float64* pA, Float64* pB)
   {
      if (!CanBeFitted(ratio, age)) return false;
      Float64 A, B;
      WBFL::Materials::ACI209Concrete::ComputeParameters(ratio, age, 1.0, FinalAge, &A, &B);
      if (B <= 0) return false; // the strength would never level off
      *pA = WBFL::Units::ConvertToSysUnits(A, WBFL::Units::Measure::Day);
      *pB = B;
      return true;
   }

   bool FitCEBFIP(Float64 ratio, Float64 age, Float64* pS)
   {
      if (!CanBeFitted(ratio, age)) return false;
      WBFL::Materials::CEBFIPConcrete::ComputeParameters(ratio, age, 1.0, FinalAge, pS);
      return true;
   }
}


////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
CConcreteMaterial::CConcreteMaterial()
{
   // Default material properties
   Type = pgsTypes::Normal;
   bHasInitial = true;
   Fci = gs_Fci;
   Fc  = gs_Fc;
   StrengthDensity = gs_StrengthDensity;
   WeightDensity = gs_WeightDensity;
   MaxAggregateSize = gs_MaxAggregateSize;
   EcK1 = 1.0;
   EcK2 = 1.0;
   CreepK1 = 1.0;
   CreepK2 = 1.0;
   ShrinkageK1 = 1.0;
   ShrinkageK2 = 1.0;
   bUserEci = false;
   Eci = gs_Eci;
   bUserEc = false;
   Ec = gs_Ec;
   bHasFct = false;
   Fct = 0;

   Ffc = WBFL::Units::ConvertToSysUnits(1.5, WBFL::Units::Measure::KSI);
   Frr = WBFL::Units::ConvertToSysUnits(0.75, WBFL::Units::Measure::KSI);
   FiberLength = WBFL::Units::ConvertToSysUnits(0.5, WBFL::Units::Measure::Inch);
   AutogenousShrinkage = 0.0;
   bPCTT = false;

   alpha_u = 0.85; // GS 1.4.2.4.2
   ecu = -0.0035; // GS 1.4.2.4.2
   bExperimental_ecu = false;
   ftcr = WBFL::Units::ConvertToSysUnits(0.75, WBFL::Units::Measure::KSI);
   ftcri = 0.75 * ftcr;
   ftloc = WBFL::Units::ConvertToSysUnits(0.75, WBFL::Units::Measure::KSI);
   etloc = 0.0025;
   gamma_u = 1.0; // GS 1.4.2.5.4

   bBasePropertiesOnInitialValues = false;

   bACIUserParameters = false;
   ACIFitAge = 0;
   CEBFIPFitAge = 0;
   CureMethod = pgsTypes::Moist;
   ACI209CementType = pgsTypes::TypeI;
   WBFL::Materials::ACI209Concrete::GetModelParameters((WBFL::Materials::CuringType)CureMethod,(WBFL::Materials::CementType)ACI209CementType,&A,&B);

   bCEBFIPUserParameters = false;
   CEBFIPCementType = pgsTypes::N;
   WBFL::Materials::CEBFIPConcrete::GetModelParameters((WBFL::Materials::CEBFIPConcrete::CementType)CEBFIPCementType,&S,&BetaSc);
}  

CConcreteMaterial::~CConcreteMaterial()
{
}

bool CConcreteMaterial::operator==(const CConcreteMaterial& rOther) const
{
   if ( Type != rOther.Type )
   {
      return false;
   }

   if ( Fc != rOther.Fc )
   {
      return false;
   }

   if ( bUserEc != rOther.bUserEc )
   {
      return false;
   }

   if ( bUserEc && !IsEqual(Ec,rOther.Ec) )
   {
      return false;
   }

   if ( bHasInitial != rOther.bHasInitial )
   {
      return false;
   }

   if ( bHasInitial )
   {
      if ( Fci != rOther.Fci )
      {
         return false;
      }

      if ( bUserEci != rOther.bUserEci )
      {
         return false;
      }

      if ( bUserEci && !IsEqual(Eci,rOther.Eci) )
      {
         return false;
      }
   }

   if ( !IsEqual( WeightDensity, rOther.WeightDensity ) )
   {
      return false;
   }

   if ( StrengthDensity != rOther.StrengthDensity )
   {
      return false;
   }

   if (MaxAggregateSize != rOther.MaxAggregateSize)
   {
      return false;
   }

   if ( EcK1 != rOther.EcK1 )
   {
      return false;
   }

   if ( EcK2 != rOther.EcK2 )
   {
      return false;
   }

   if ( CreepK1 != rOther.CreepK1 )
   {
      return false;
   }

   if ( CreepK2 != rOther.CreepK2 )
   {
      return false;
   }

   if ( ShrinkageK1 != rOther.ShrinkageK1 )
   {
      return false;
   }

   if ( ShrinkageK2 != rOther.ShrinkageK2 )
   {
      return false;
   }

   if ( bHasFct != rOther.bHasFct )
   {
      return false;
   }

   if ( bHasFct && !IsEqual(Fct,rOther.Fct) )
   {
      return false;
   }

   if (Type == pgsTypes::PCI_UHPC)
   {
      if (!IsEqual(Ffc, rOther.Ffc))
         return false;

      if (!IsEqual(Frr, rOther.Frr))
         return false;

      if (!IsEqual(AutogenousShrinkage,rOther.AutogenousShrinkage))
         return false;

      if (!IsEqual(FiberLength,rOther.FiberLength))
         return false;

      if (bPCTT != rOther.bPCTT)
         return false;
   }

   if (Type == pgsTypes::UHPC)
   {
      if (!IsEqual(alpha_u, rOther.alpha_u))
         return false;

      if (bExperimental_ecu != rOther.bExperimental_ecu)
         return false;

      if (bExperimental_ecu && !IsEqual(ecu, rOther.ecu, 1.0E-6))
         return false;

      if (!IsEqual(ftcri, rOther.ftcri))
         return false;

      if (!IsEqual(ftcr, rOther.ftcr))
         return false;

      if (!IsEqual(ftloc, rOther.ftloc))
         return false;

      if (!IsEqual(etloc, rOther.etloc, 1.0E-6))
         return false;

      if (!IsEqual(gamma_u, rOther.gamma_u))
         return false;

      if (!IsEqual(FiberLength, rOther.FiberLength))
         return false;
   }

   if ( bBasePropertiesOnInitialValues != rOther.bBasePropertiesOnInitialValues )
   {
      return false;
   }

   if ( bACIUserParameters != rOther.bACIUserParameters )
   {
      return false;
   }

   if ( bACIUserParameters )
   {
      if ( !IsEqual(A,rOther.A) )
      {
         return false;
      }

      if ( !IsEqual(B,rOther.B) )
      {
         return false;
      }

      if ( !IsEqual(ACIFitAge,rOther.ACIFitAge) )
      {
         return false;
      }
   }
   else
   {
      if ( CureMethod != rOther.CureMethod )
      {
         return false;
      }

      if ( ACI209CementType != rOther.ACI209CementType )
      {
         return false;
      }
   }

   if ( bCEBFIPUserParameters )
   {
      if ( !IsEqual(S,rOther.S) )
      {
         return false;
      }

      if ( !IsEqual(BetaSc,rOther.BetaSc) )
      {
         return false;
      }

      if ( !IsEqual(CEBFIPFitAge,rOther.CEBFIPFitAge) )
      {
         return false;
      }
   }
   else
   {
      if ( CEBFIPCementType != rOther.CEBFIPCementType )
      {
         return false;
      }
   }

   if ( CEBFIPCementType != rOther.CEBFIPCementType )
   {
      return false;
   }


   return true;
}

bool CConcreteMaterial::operator!=(const CConcreteMaterial& rOther) const
{
   return !operator==(rOther);
}

void CConcreteMaterial::Validate(bool isStrengthAtTimeOfLoadingUsed, WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;

   const bool isInitialUsed = bHasInitial && (!isStrengthAtTimeOfLoadingUsed || bBasePropertiesOnInitialValues);
   const bool isFinalUsed = !(isStrengthAtTimeOfLoadingUsed && bHasInitial && bBasePropertiesOnInitialValues);

   RequirePositive(report, WeightDensity, _T("PGS.Concrete.WeightDensity"), _T("The unit weight of concrete for dead load"));
   RequirePositive(report, StrengthDensity, _T("PGS.Concrete.StrengthDensity"), _T("The unit weight of concrete for strength"));

   if (isInitialUsed)
   {
      RequirePositive(report, Fci, _T("PGS.Concrete.Fci"), _T("The initial concrete strength"));
      if (bUserEci) RequirePositive(report, Eci, _T("PGS.Concrete.Eci"), _T("The initial modulus of elasticity"));
   }

   if (isFinalUsed)
   {
      RequirePositive(report, Fc, _T("PGS.Concrete.Fc"), _T("The concrete strength"));
      if (bUserEc) RequirePositive(report, Ec, _T("PGS.Concrete.Ec"), _T("The modulus of elasticity"));
   }

   // The same strength can differ in the last digits if it was converted from other units, as in files of version 2
   if (isInitialUsed && isFinalUsed && !::IsLE(Fci, Fc, 1.0e-6 * Fc))
   {
      report.AddError(_T("PGS.Concrete.FciNotMoreThanFc"), _T("The initial concrete strength can't be greater than the final concrete strength."), { {_T("fci"), Fci}, {_T("fc"), Fc} });
   }

   // The material models of the UHPC specifications don't apply to concrete with less strength
   // PCI-UHPC: 17.4 ksi (120 MPa). UHPC: AASHTO UHPC guide specification 1.1, 18 ksi
   if (Type == pgsTypes::PCI_UHPC && isFinalUsed && !::IsGE(gs_MinFcPCIUHPC, Fc))
   {
      report.AddError(_T("PGS.Concrete.MinFcPCIUHPC"), _T("The strength of PCI-UHPC must be at least 17.4 ksi (120 MPa)."), { {_T("fc"), Fc} });
   }
   else if (Type == pgsTypes::UHPC)
   {
      if (isFinalUsed && !::IsGE(gs_MinFcUHPC, Fc)) report.AddError(_T("PGS.Concrete.MinFcUHPC"), _T("The strength of UHPC must be at least 18 ksi (124 MPa)."), { {_T("fc"), Fc} });
      if (!::IsLE(ftcr, ftloc)) report.AddError(_T("PGS.Concrete.CrackingNotMoreThanLocalization"), _T("The effective cracking strength of UHPC can't be greater than its localization strength."), { {_T("ftcr"), ftcr}, {_T("ftloc"), ftloc} });
   }
}

CConcreteMaterial::FittedModels CConcreteMaterial::FitStrengthCurve(Float64 age)
{
   FittedModels fitted;
   if (!bHasInitial || Fc <= 0)
   {
      return fitted;
   }

   fitted.ACI = FitACI(Fci / Fc, age, &A, &B);
   if (fitted.ACI)
   {
      bACIUserParameters = true;
      ACIFitAge = age;
   }

   fitted.CEBFIP = FitCEBFIP(Fci / Fc, age, &S);
   if (fitted.CEBFIP)
   {
      bCEBFIPUserParameters = true;
      CEBFIPFitAge = age;
   }

   return fitted;
}

bool CConcreteMaterial::RefitStrengthCurve(Float64 age, PrestressLossCriteria::TimeDependentConcreteModelType model)
{
   using Model = PrestressLossCriteria::TimeDependentConcreteModelType;

   // The ratio comes from the old curve, not from the saved strengths: the one that wasn't input can be an old value, or can have been
   // calculated from the old curve at the new age
   Float64 usedRatio = 0;
   bool bChanged = false;
   if (IsStrengthCurveFittedForAnotherAge(age, Model::ACI209))
   {
      const auto ratio = GetACIRatio(ACIFitAge, WBFL::Units::ConvertFromSysUnits(A, WBFL::Units::Measure::Day), B);
      if (FitACI(ratio, age, &A, &B))
      {
         ACIFitAge = age;
         bChanged = true;
         if (model != Model::CEBFIP) usedRatio = ratio; // the AASHTO model has the strength curve of ACI 209
      }
   }

   if (IsStrengthCurveFittedForAnotherAge(age, Model::CEBFIP))
   {
      const auto ratio = GetCEBFIPRatio(CEBFIPFitAge, S);
      if (FitCEBFIP(ratio, age, &S))
      {
         CEBFIPFitAge = age;
         bChanged = true;
         if (model == Model::CEBFIP) usedRatio = ratio;
      }
   }

   if (0 < usedRatio && bHasInitial)
   {
      // Coefficients are rounded in the dialog. A difference of that size isn't a reason to change a strength.
      Float64& other = bBasePropertiesOnInitialValues ? Fc : Fci;
      const Float64 value = bBasePropertiesOnInitialValues ? Fci / usedRatio : Fc * usedRatio;
      if (!::IsEqual(other, value, 0.001 * value)) other = value;
   }

   return bChanged;
}

bool CConcreteMaterial::IsStrengthCurveFittedForAnotherAge(Float64 age, PrestressLossCriteria::TimeDependentConcreteModelType model) const
{
   const bool isCEBFIP = model == PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP;
   const auto fitAge = isCEBFIP ? CEBFIPFitAge : ACIFitAge; // a deck has no initial strength, but its curve can be fitted in the dialog
   return (isCEBFIP ? bCEBFIPUserParameters : bACIUserParameters) && 0 < fitAge && !IsSameAge(fitAge, age);
}

void CConcreteMaterial::FindFitAges()
{
   // Files from before the age was saved don't say if the coefficients were fitted, or typed by the user. A curve that was fitted goes
   // through Fc at 28 days, so A/28 + B = 1. The dialog rounds A and B, which gives up to 0.0002 in the files that were looked at. The
   // values in the tables of ACI 209 are off by 0.002 or more. The age is where the curve has the initial strength.
   // If the coefficients don't meet this, they are taken as typed by the user, and stay as they are.
   ACIFitAge = 0;
   CEBFIPFitAge = 0;
   if (!bHasInitial || !bACIUserParameters || Fci <= 0 || Fc <= Fci)
   {
      return;
   }

   const auto a = WBFL::Units::ConvertFromSysUnits(A, WBFL::Units::Measure::Day);
   const auto ratio = Fci / Fc;
   if (0.0005 < fabs(a / FinalAge + B - 1) || 1 <= B * ratio)
   {
      return;
   }

   const auto age = floor(100 * a * ratio / (1 - B * ratio) + 0.5) / 100;
   if (0 < age && age < FinalAge)
   {
      ACIFitAge = age;

      // Every S gives a curve through Fc at 28 days, so S alone doesn't say if it was fitted. It was if it gives the same strength.
      if (bCEBFIPUserParameters && fabs(GetCEBFIPRatio(age, S) - ratio) < 0.001) CEBFIPFitAge = age;
   }
}

void CConcreteMaterial::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("Concrete"),6.0);
   pStrSave->Property(_T("Type"), WBFL::LRFD::ConcreteUtil::GetTypeName((WBFL::Materials::ConcreteType)Type,false).c_str());
   pStrSave->Property(_T("Fc"), Fc);

   pStrSave->Property(_T("UserEc"), bUserEc);

   if ( bUserEc )
   {
      pStrSave->Property(_T("Ec"), Ec);
   }

   pStrSave->Property(_T("WeightDensity"), WeightDensity);
   pStrSave->Property(_T("StrengthDensity"), StrengthDensity);
   pStrSave->Property(_T("MaxAggregateSize"), MaxAggregateSize);
   
   //pStrSave->Property(_T("FiberLength"), FiberLength); // added in version 4, removed in version 6
   // This parameter should never have been saved with the conventional concrete properties. It only applies to UHPC and is stored with the UHPC parameters.

   pStrSave->Property(_T("InitialParameters"), bHasInitial);
   if ( bHasInitial )
   {
      pStrSave->Property(_T("Fci"), Fci);
      pStrSave->Property(_T("UserEci"), bUserEci);
      
      if ( bUserEci )
      {
         pStrSave->Property(_T("Eci"), Eci);
      }
   }


   // AASHTO Properties
   pStrSave->BeginUnit(_T("AASHTO"),1.0);
   pStrSave->Property(_T("EcK1"), EcK1);
   pStrSave->Property(_T("EcK2"), EcK2);
   pStrSave->Property(_T("CreepK1"), CreepK1);
   pStrSave->Property(_T("CreepK2"), CreepK2);
   pStrSave->Property(_T("ShrinkageK1"), ShrinkageK1);
   pStrSave->Property(_T("ShrinkageK2"), ShrinkageK2);

   if ( Type != pgsTypes::Normal ) // this should have been if LWC since it doesn't apply to UHPC, but it is done now so leave it alone
   {
      pStrSave->Property(_T("HasFct"), bHasFct);
      if ( bHasFct )
      {
         pStrSave->Property(_T("Fct"), Fct);
      }
   }
   pStrSave->EndUnit(); // AASHTO

   // Added in Version 3
   pStrSave->BeginUnit(_T("PCI_UHPC"), 2.0);
   pStrSave->Property(_T("Ffc"), Ffc);
   pStrSave->Property(_T("Frr"), Frr);
   pStrSave->Property(_T("FiberLength"), FiberLength);
   pStrSave->Property(_T("AutogenousShrinkage"), AutogenousShrinkage); // added in PCI_UHPC version 2
   pStrSave->Property(_T("PCTT"), bPCTT);
   pStrSave->EndUnit(); // PCI_UHPC

   // Added in Version 5
   pStrSave->BeginUnit(_T("UHPC"), 3.0);
   pStrSave->Property(_T("alpha_u"), alpha_u); // added in UHPC version 2
   pStrSave->Property(_T("Experimental_ecu"), bExperimental_ecu);
   if(bExperimental_ecu) pStrSave->Property(_T("ecu"), ecu); // added in UHPC version 2
   pStrSave->Property(_T("ftcri"), ftcri);
   pStrSave->Property(_T("ftcr"), ftcr);
   pStrSave->Property(_T("ftloc"), ftloc);
   pStrSave->Property(_T("etloc"), etloc);
   pStrSave->Property(_T("gamma_u"), gamma_u); // added in UHPC version 3
   pStrSave->Property(_T("FiberLength"), FiberLength);
   pStrSave->EndUnit(); // UHPC

   pStrSave->Property(_T("BasePropertiesOnInitialValues"), bBasePropertiesOnInitialValues);

   // ACI
   pStrSave->BeginUnit(_T("ACI"),2.0);
   pStrSave->Property(_T("UserProperties"), bACIUserParameters);
   pStrSave->Property(_T("A"), A);
   pStrSave->Property(_T("B"), B);
   pStrSave->Property(_T("CureMethod"), CureMethod);
   pStrSave->Property(_T("CementType"), ACI209CementType);
   pStrSave->Property(_T("FitAge"), ACIFitAge); // added in ACI version 2
   pStrSave->EndUnit(); // ACI

   // CEB-FIP (added in version 2)
   pStrSave->BeginUnit(_T("CEBFIP"),3.0);
   pStrSave->Property(_T("UserProperties"), bCEBFIPUserParameters); // added in version 2
   pStrSave->Property(_T("S"), S); // added in version 2
   pStrSave->Property(_T("BetaSc"), BetaSc); // added in version 2
   pStrSave->Property(_T("CementType"), CEBFIPCementType);
   pStrSave->Property(_T("FitAge"), CEBFIPFitAge); // added in CEBFIP version 3
   pStrSave->EndUnit(); // CEBFIP

   pStrSave->EndUnit(); // concrete
}

void CConcreteMaterial::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("Concrete"));

   Float64 version = pStrLoad->GetVersion();

   Type = (pgsTypes::ConcreteType)WBFL::LRFD::ConcreteUtil::GetTypeFromTypeName(WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type")).c_str());

   Fc = WBFL::System::Read<Float64>(pStrLoad, _T("Fc"));

   bUserEc = WBFL::System::Read<bool>(pStrLoad, _T("UserEc"));

   if ( bUserEc )
   {
      Ec = WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
   }

   WeightDensity = WBFL::System::Read<Float64>(pStrLoad, _T("WeightDensity"));

   StrengthDensity = WBFL::System::Read<Float64>(pStrLoad, _T("StrengthDensity"));

   MaxAggregateSize = WBFL::System::Read<Float64>(pStrLoad, _T("MaxAggregateSize"));

   if (3 < version && version < 6)
   {
      // added in version 4 and removed in version 6
      // This parameter should never have been saved with the conventional concrete properties. It only applies to UHPC and is stored with the UHPC parameters.
      // Load the parameter then throw it away.
      (void)WBFL::System::Read<Float64>(pStrLoad, _T("FiberLength"));
      //FiberLength = var.dblVal;
   }

   bHasInitial = WBFL::System::Read<bool>(pStrLoad, _T("InitialParameters"));

   if ( bHasInitial )
   {
      Fci = WBFL::System::Read<Float64>(pStrLoad, _T("Fci"));

      bUserEci = WBFL::System::Read<bool>(pStrLoad, _T("UserEci"));
      
      if ( bUserEci )
      {
         Eci = WBFL::System::Read<Float64>(pStrLoad, _T("Eci"));
      }
   }


   // AASHTO
   pStrLoad->BeginUnit(_T("AASHTO"));


   EcK1 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK1"));

   EcK2 = WBFL::System::Read<Float64>(pStrLoad, _T("EcK2"));

   CreepK1 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK1"));

   CreepK2 = WBFL::System::Read<Float64>(pStrLoad, _T("CreepK2"));

   ShrinkageK1 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK1"));

   ShrinkageK2 = WBFL::System::Read<Float64>(pStrLoad, _T("ShrinkageK2"));

   if ( Type != pgsTypes::Normal )
   {
      bHasFct = WBFL::System::Read<bool>(pStrLoad, _T("HasFct"));

      if ( bHasFct )
      {
         Fct = WBFL::System::Read<Float64>(pStrLoad, _T("Fct"));
      }
   }

   pStrLoad->EndUnit(); // AASHTO


   if(2 < version)
   {
      // added in Version 3
      pStrLoad->BeginUnit(_T("PCI_UHPC"));

      Float64 uhpc_version = pStrLoad->GetVersion();
      
      
      Ffc = WBFL::System::Read<Float64>(pStrLoad, _T("Ffc"));
      
      Frr = WBFL::System::Read<Float64>(pStrLoad, _T("Frr"));

      FiberLength = WBFL::System::Read<Float64>(pStrLoad, _T("FiberLength"));

      if (1 < uhpc_version)
      {
          // added in PCI_UHPC version 2
         AutogenousShrinkage = WBFL::System::Read<Float64>(pStrLoad, _T("AutogenousShrinkage"));
      }

      bPCTT = WBFL::System::Read<bool>(pStrLoad, _T("PCTT"));

      pStrLoad->EndUnit(); // PCI_UHPC
   }

   if (4 < version)
   {
      // added in Version 5
      if (!pStrLoad->BeginUnit(_T("UHPC")))
      { 
         // during early development this data block was called FHWA_UHPC
         // if BeginLoad(UHPC) files, try the old name
         pStrLoad->BeginUnit(_T("FHWA_UHPC"));
      }

      Float64 uhpc_version = pStrLoad->GetVersion();

      if (1 < uhpc_version)
      {
         // added in version 2
         alpha_u = WBFL::System::Read<Float64>(pStrLoad, _T("alpha_u"));

         bExperimental_ecu = WBFL::System::Read<bool>(pStrLoad, _T("Experimental_ecu"));
         if (bExperimental_ecu)
         {
            ecu = WBFL::System::Read<Float64>(pStrLoad, _T("ecu"));
         }
      }

      ftcri = WBFL::System::Read<Float64>(pStrLoad, _T("ftcri"));

      ftcr = WBFL::System::Read<Float64>(pStrLoad, _T("ftcr"));

      ftloc = WBFL::System::Read<Float64>(pStrLoad, _T("ftloc"));

      etloc = WBFL::System::Read<Float64>(pStrLoad, _T("etloc"));

      if (2 < uhpc_version)
      {
         // added in Version 3
         gamma_u = WBFL::System::Read<Float64>(pStrLoad, _T("gamma_u"));
      }

      FiberLength = WBFL::System::Read<Float64>(pStrLoad, _T("FiberLength"));

      pStrLoad->EndUnit(); // UHPC
   }

   bBasePropertiesOnInitialValues = WBFL::System::Read<bool>(pStrLoad, _T("BasePropertiesOnInitialValues"));

   // ACI
   pStrLoad->BeginUnit(_T("ACI"));
   Float64 aciVersion = pStrLoad->GetVersion();
   bACIUserParameters = WBFL::System::Read<bool>(pStrLoad, _T("UserProperties"));

   A = WBFL::System::Read<Float64>(pStrLoad, _T("A"));

   B = WBFL::System::Read<Float64>(pStrLoad, _T("B"));

   CureMethod = (pgsTypes::CureMethod)static_cast<Int16>(WBFL::System::Read<Int32>(pStrLoad, _T("CureMethod")));

   ACI209CementType = (pgsTypes::ACI209CementType)static_cast<Int16>(WBFL::System::Read<Int32>(pStrLoad, _T("CementType")));

   if ( 1 < aciVersion )
   {
      // added in ACI version 2
      ACIFitAge = WBFL::System::Read<Float64>(pStrLoad, _T("FitAge"));
   }

   pStrLoad->EndUnit(); // ACI

   // CEB-FIP (added in version 2)
   if ( 1.0 < version )
   {
      pStrLoad->BeginUnit(_T("CEBFIP"));
      Float64 cebFipVersion = pStrLoad->GetVersion();
      if ( 1 < cebFipVersion )
      {
         bCEBFIPUserParameters = WBFL::System::Read<bool>(pStrLoad, _T("UserProperties"));

         S = WBFL::System::Read<Float64>(pStrLoad, _T("S"));

         BetaSc = WBFL::System::Read<Float64>(pStrLoad, _T("BetaSc"));
      }

      CEBFIPCementType = (pgsTypes::CEBFIPCementType)static_cast<Int16>(WBFL::System::Read<Int32>(pStrLoad, _T("CementType")));

      if ( 2 < cebFipVersion )
      {
         // added in CEBFIP version 3
         CEBFIPFitAge = WBFL::System::Read<Float64>(pStrLoad, _T("FitAge"));
      }

      if ( cebFipVersion < 2 )
      {
         WBFL::Materials::CEBFIPConcrete::GetModelParameters((WBFL::Materials::CEBFIPConcrete::CementType)CEBFIPCementType,&S,&BetaSc);
      }

      pStrLoad->EndUnit(); // CEBFIP
   }

   if ( aciVersion < 2 )
   {
      // the fit ages were added in ACI version 2 and CEBFIP version 3
      FindFitAges();
   }

   pStrLoad->EndUnit(); // concrete
}

