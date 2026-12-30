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

#include <PgsExt\PgsExtLib.h>
#include <PgsExt\DistributionFactorStatus.h>

#include <AgentTools.h>
#include <EAF\Broker.h>
#include <IFace\DistributionFactors.h>
#include <PsgLib\PGSExceptions.h>

using namespace WBFL::EAF;
using WBFL::LRFD::RangeOfApplicabilityAction;

namespace
{
   constexpr LPCTSTR IgnoreLimits = _T("IgnoreLimits");
   constexpr LPCTSTR LeverRuleOutsideLimits = _T("LeverRuleOutsideLimits");
   constexpr LPCTSTR LeverRule = _T("LeverRule");
   constexpr LPCTSTR OneValue = _T("OneValue");

   struct Method { pgsTypes::DistributionFactorMethod Method; RangeOfApplicabilityAction Action; };

   Method GetMethod(const std::_tstring& id)
   {
      if (id == LeverRule) return { pgsTypes::LeverRule, RangeOfApplicabilityAction::Ignore };
      return { pgsTypes::Calculated, id == LeverRuleOutsideLimits ? RangeOfApplicabilityAction::IgnoreUseLeverRule : RangeOfApplicabilityAction::Ignore };
   }

   // The Status Center can have the item longer than the project has its agents, so the item doesn't keep the broker
   std::shared_ptr<Broker> Lock(const std::weak_ptr<Broker>& pWeakBroker)
   {
      auto pBroker = pWeakBroker.lock();
      PRECONDITION_NOT_NULL(pBroker); // the project is closed, so nobody can choose a resolution
      return pBroker;
   }

   Resolution MakeMethodResolution(const std::weak_ptr<Broker>& pWeakBroker, LPCTSTR id, LPCTSTR title, LPCTSTR explanation)
   {
      return { id, title, explanation, {}, [pWeakBroker, id = std::_tstring(id)](const ResolutionValues&)
      {
         const auto [method, action] = GetMethod(id);
         GET_IFACE2(Lock(pWeakBroker), IDistributionFactorInput, pInput);
         pInput->SetMethod(method, action);
      } };
   }

   void EnterFactors(const std::shared_ptr<Broker>& pBroker, const ResolutionValues& values)
   {
      const auto& fill = values.at(_T("fill"));
      GET_IFACE2(pBroker, IDistributionFactorInput, pInput);
      if (fill != OneValue)
      {
         const auto [method, action] = GetMethod(fill);
         pInput->Enter(pInput->Calculate(method, action));
         return;
      }

      const auto found = values.find(_T("value"));
      if (found == values.end()) PGS_THROW_INPUT(InvalidValue, _T("Give the value to use for all distribution factors."));
      const Float64 factor = _tstof(found->second.c_str());
      auto rows = pInput->GetAllRows();
      for (auto& row : rows.Spans) row.PositiveMoment = row.NegativeMoment = row.Shear = { factor, factor };
      for (auto& row : rows.Piers) row.NegativeMoment = { factor, factor };
      pInput->Enter(rows);
   }
}

StatusEntry PGS::CreateRefinedAnalysisStatus(const std::weak_ptr<Broker>& pBroker, const std::_tstring& message)
{
   StatusEntry entry;
   entry.Finding.Severity = WBFL::System::ValidationSeverity::Error;
   entry.Finding.Rule = RangeOfApplicabilityRule;
   entry.Finding.Message = message;
   entry.Location = InputLocation{ DistributionFactorsPart };

   entry.Resolutions.push_back(MakeMethodResolution(pBroker, IgnoreLimits, _T("Use the equations and ignore the limits"),
      _T("The factors are calculated with the equations, although the bridge is outside of their range of applicability. The engineer must decide if the results can be used for this bridge.")));
   entry.Resolutions.push_back(MakeMethodResolution(pBroker, LeverRuleOutsideLimits, _T("Use the lever rule where a limit is exceeded"),
      _T("The factors are calculated with the equations. Where the bridge is outside of their range of applicability, the lever rule is used.")));
   entry.Resolutions.push_back(MakeMethodResolution(pBroker, LeverRule, _T("Use the lever rule for all distribution factors"),
      _T("All factors are calculated with the lever rule.")));
   entry.Resolutions.push_back({ DirectInputResolution, _T("Enter the distribution factors"),
      _T("The project uses factors that you enter, for example from a refined analysis. They can be filled in with calculated values first. Entered factors don't change when the bridge changes."),
      { { _T("fill"), _T("How to fill in the factors"), { IgnoreLimits, LeverRuleOutsideLimits, LeverRule, OneValue } },
        { _T("value"), _T("The value for all factors, for OneValue"), {}, std::nullopt, false } },
      [pBroker](const ResolutionValues& values) { EnterFactors(Lock(pBroker), values); } });
   return entry;
}

StatusEntry PGS::CreateDistributionFactorWarning(const std::_tstring& message)
{
   StatusEntry entry;
   entry.Finding.Severity = WBFL::System::ValidationSeverity::Warning;
   entry.Finding.Rule = _T("PGS.LiveLoad.DistributionFactorMethod");
   entry.Finding.Message = message;
   entry.Location = InputLocation{ DistributionFactorsPart };
   return entry;
}
