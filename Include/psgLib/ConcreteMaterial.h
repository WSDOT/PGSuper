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
#pragma once

#include <System/IStructuredLoad.h>
#include <System/IStructuredSave.h>
#include "PsgLibLib.h"
#include "PrestressLossCriteria.h"
#include <System\ValidationReport.h>

/*****************************************************************************
CLASS 
   CConcreteMaterial

   Utility class for concrete material input parameters.

DESCRIPTION
   Utility class for concrete material input parameters.

LOG
   rab : 06.23.2008 : Created file
*****************************************************************************/

class PSGLIBCLASS CConcreteMaterial
{
public:
   pgsTypes::ConcreteType Type;

   // General Concrete Parameters
   Float64 Fc; // 28-day concrete strength
   Float64 WeightDensity;
   Float64 StrengthDensity;
   Float64 MaxAggregateSize;
   bool    bUserEc; // if true, Ec is a user input value
   Float64 Ec; // 28-day secant modulus

   // Initial concrete strength and modulus
   bool    bHasInitial; //if true the concrete has initial values: Fci, bUserEci, and Eci are applicable, otherwise they are undefined
   Float64 Fci; // strength at application of load (at release for pretension, at jacking for post-tension). Not used for plain reinforced concrete
   bool    bUserEci; // if true, Eci is a user input value
   Float64 Eci;

   // Parameters for the AASHTO LRFD Material Model
   Float64 EcK1;
   Float64 EcK2;
   Float64 CreepK1;
   Float64 CreepK2;
   Float64 ShrinkageK1;
   Float64 ShrinkageK2;
   bool    bHasFct; // if true, the concrete model is defined with Fct
   Float64 Fct;

   // PCI-UHPC Parameters
   Float64 Ffc; // Concrete stress at first cracking
   Float64 Frr; // Post-cracking tensile strength
   Float64 FiberLength;
   Float64 AutogenousShrinkage; // Autogenous (chemical) shrinkage
   bool bPCTT; // Post-cure thermal treatment

   // AASHTO-UHPC Parameters
   Float64 alpha_u; // compression response reduction factor
   Float64 ecu; // ultimate compressive strain
   bool bExperimental_ecu;
   Float64 ftcri; // tensile strength at release
   Float64 ftcr; // tensile strength at final
   Float64 ftloc; // tensile strength at localization
   Float64 etloc; // localization strain
   Float64 gamma_u; // reduction factor to account for undesirable fiber orientation or other effects

   // Time Dependent Models - General
   bool bBasePropertiesOnInitialValues; // if true, and if bHasInitial is true, the time dependent
                                            // concrete models are based on Fci and Eci, otherwise they are
                                            // based on Fc and Ec.

   // Parameters for the ACI 209R-92 Model
   // also used for LRFD time-dependent concrete
   bool bACIUserParameters; // if true, A and B are user defined parameters, otherwise look up A and B based on cure method and cement type
   Float64 A, B; // A has system units of Time
   pgsTypes::CureMethod CureMethod;
   pgsTypes::ACI209CementType ACI209CementType;
   Float64 ACIFitAge; // Age in days at which A and B were fitted to the initial strength (FitStrengthCurve). 0 = A and B weren't fitted

   // Parameters for the CEB-FIP Model
   bool bCEBFIPUserParameters; // if true, S and BetaSc are used defined parameters, otherwise look up S and BetaSc based on cement type
   Float64 S, BetaSc;
   pgsTypes::CEBFIPCementType CEBFIPCementType;
   Float64 CEBFIPFitAge; // Age in days at which S was fitted to the initial strength (FitStrengthCurve). 0 = S wasn't fitted


   CConcreteMaterial();
   ~CConcreteMaterial();

   bool operator==(const CConcreteMaterial& rOther) const;
   bool operator!=(const CConcreteMaterial& rOther) const;

   /// Adds the problems in this input to the report
   ///
   /// Both strengths are always saved, even if only one of them is used. With the time-step method and limit states that use the
   /// strength at the time of loading, the strength at every age is calculated from the one that was input. The other saved
   /// value can be an old one, so it isn't checked, or compared with the one that is used. If the limit states use the specified
   /// strengths (pgsTypes::lscSpecifiedStrength), both are used with every loss method (IMaterials::GetSegmentDesignFc).
   /// @param isStrengthAtTimeOfLoadingUsed true for the time-step method with limit states that use the strength at the time of loading
   void Validate(bool isStrengthAtTimeOfLoadingUsed, WBFL::System::ValidationReport& report) const;

   /// Calculates A and B, and S, so the strength curves go through Fci at this age and through Fc at 28 days
   ///
   /// @param age age of the concrete in days when the initial strength is needed, such as the curing time at release
   /// @return the models that were fitted. A curve can't go through both strengths if the age is 28 days or more. With the ACI model
   /// it can't if the strength would have to grow faster than the age (Fci/Fc <= age/28). A model that isn't fitted is as it was.
   struct FittedModels { bool ACI = false; bool CEBFIP = false; };
   FittedModels FitStrengthCurve(Float64 age);

   /// Fits the curves again if they were fitted for another age, for example because the curing time was changed
   ///
   /// The strengths that were specified don't change with the age, so the new curve has the same Fci/Fc at the new age as the old curve
   /// had at the old age. The strength that wasn't input is set to the value on the curve of the time-dependent model that is used.
   /// Coefficients from the tables, or typed by the user, aren't changed.
   /// @return true if something changed
   bool RefitStrengthCurve(Float64 age, PrestressLossCriteria::TimeDependentConcreteModelType model);

   /// Returns true if the coefficients of this model were fitted for another age
   bool IsStrengthCurveFittedForAnotherAge(Float64 age, PrestressLossCriteria::TimeDependentConcreteModelType model) const;

	void Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
	void Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

private:
   void FindFitAges();
};
