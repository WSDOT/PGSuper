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

#include "stdafx.h"
#include "InputRuleSet.h"
#include <map>

Uint32 PGS::InputRuleSet::GetSetOfRule(const std::_tstring& rule)
{
   // Rules that aren't here are from set 1. Example: { _T("PGS.Deck.Depth"), 2 } if the rule for the depth became stricter in set 2.
   static const std::map<std::_tstring, Uint32> laterRules
   {
      { _T("PGS.Timeline.CuringTime"), 2 },
      { _T("PGS.Criteria.ShearMethodOfEdition"), NotFromFile },
      { _T("PGS.Criteria.TimeStepNeedsTransformed"), 3 },
      { _T("PGS.Criteria.SplicedGirdersNeedTimeStep"), 3 },
   };
   const auto found = laterRules.find(rule);
   return found == laterRules.end() ? 1 : found->second;
}

WBFL::System::ValidationReport PGS::InputRuleSet::GetErrorsNotFromProgram(const WBFL::System::ValidationReport& report, Uint32 fileRuleSet)
{
   WBFL::System::ValidationReport errors;
   for (const auto& entry : report.GetEntries())
   {
      if (entry.Severity == WBFL::System::ValidationSeverity::Error && GetSetOfRule(entry.Rule) <= fileRuleSet)
      {
         errors.AddError(entry.Rule, entry.Message, entry.Context);
      }
   }
   return errors;
}
