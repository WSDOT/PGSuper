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

// ProjectAgentImp.cpp : Implementation of CProjectAgentImp

#include "StdAfx.h"
#include <psgLib/PGSExceptions.h>

using namespace PGS;

std::_tstring XInput::GetReasonText() const
{
   switch (GetReasonCode())
   {
   case Reason::InvalidValue:        return _T("The value isn't valid");
   case Reason::UnknownLibraryEntry: return _T("The library entry doesn't exist");
   case Reason::BridgeCantBeBuilt:   return _T("The bridge can't be built from the input");
   case Reason::FileNotFromProgram:  return _T("The file has input that the program doesn't save");
   }
   return XBaseT::GetReasonText();
}

WBFL::System::LogSeverity XInput::GetLogSeverity() const noexcept
{
   return WBFL::System::LogSeverity::Warning;
}

std::_tstring XUnwind::GetReasonText() const
{
   switch (GetReasonCode())
   {
   case Reason::ModelHasErrors:          return _T("The input has errors");
   case Reason::Unstable:                return _T("The bridge isn't stable");
   case Reason::RefinedAnalysisRequired: return _T("The approximate methods of the specification don't apply");
   case Reason::OutsideSpecification:    return _T("A value is outside the range of the specification");
   case Reason::SpecificationEdition:    return _T("The method needs another edition of the specification");
   case Reason::ProjectCriteria:         return _T("The project criteria doesn't have a required setting");
   case Reason::AnalysisFailed:          return _T("The analysis failed");
   case Reason::ImportFailed:            return _T("The import failed");
   case Reason::ExportFailed:            return _T("The export failed");
   case Reason::Cancelled:               return _T("The user cancelled the request");
   }
   return XBaseT::GetReasonText();
}

WBFL::System::LogSeverity XUnwind::GetLogSeverity() const noexcept
{
   return GetReasonCode() == Reason::Cancelled ? WBFL::System::LogSeverity::Info : WBFL::System::LogSeverity::Error;
}
