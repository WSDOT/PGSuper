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

#include <PgsExt\PgsExtExp.h>
#include <EAF\StatusEntry.h>
#include <memory>

namespace WBFL::EAF { class Broker; }

/// Status Center items for live load distribution factors
namespace PGS
{
   /// Identifies the problem to windows, scripts and tests
   inline constexpr LPCTSTR RangeOfApplicabilityRule = _T("PGS.LiveLoad.RangeOfApplicability");
   inline constexpr LPCTSTR DistributionFactorsPart = _T("PGS.DistributionFactors");
   inline constexpr LPCTSTR DirectInputResolution = _T("DirectInput");

   /// The factors can't be calculated, because the bridge is outside of the range of applicability of the equations.
   /// The resolutions are the choices that the engineer has: ignore the limits, the lever rule, or entered factors.
   /// @param message what is out of range, for the user
   PGSEXTFUNC WBFL::EAF::StatusEntry CreateRefinedAnalysisStatus(const std::weak_ptr<WBFL::EAF::Broker>& pBroker, const std::_tstring& message);

   /// The factors are found in another way than with the equations of the specification
   PGSEXTFUNC WBFL::EAF::StatusEntry CreateDistributionFactorWarning(const std::_tstring& message);
}
