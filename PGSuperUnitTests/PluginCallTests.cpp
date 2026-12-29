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

#include "CppUnitTest.h"
#include "../PGSuperAppPlugin/PluginCall.h"
#include <System/ExpectThrow.h>
#include <stdexcept>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using WBFL::System::ExpectThrow;

namespace PGSuperUnitTests
{
   TEST_CLASS(PluginCallTests)
   {
   public:
      TEST_METHOD(Result_IsReturned)
      {
         Assert::IsTrue(PGS::CallPlugin(_T("Importer"), [] { return true; }));
         Assert::IsFalse(PGS::CallPlugin(_T("Importer"), [] { return false; }));
      }

      TEST_METHOD(FailedRequest_KeepsItsMessage)
      {
         const auto x = ExpectThrow<PGS::XUnwind>([] { PGS::CallPlugin(_T("Exporter"), [] { PGS_THROW_UNWIND(ExportFailed, _T("The file can't be written")); }); });
         Assert::IsTrue(x.GetReasonCode() == PGS::XUnwind::Reason::ExportFailed);
         Assert::AreEqual(_T("The file can't be written"), x.GetUserMessage().c_str());
      }

      TEST_METHOD(RefusedInput_KeepsItsMessage)
      {
         const auto x = ExpectThrow<PGS::XInput>([] { PGS::CallPlugin(_T("Importer"), [] { PGS_THROW_INPUT(InvalidValue, _T("The span length is negative")); }); });
         Assert::AreEqual(_T("The span length is negative"), x.GetUserMessage().c_str());
      }

      TEST_METHOD(UnexpectedError_NamesThePluginAndKeepsTheCause)
      {
         const auto x = ExpectThrow<PGS::XShutDown>([] { PGS::CallPlugin(_T("My Exporter"), [] { std::vector<int>().at(1); }); });
         Assert::IsTrue(x.GetUserMessage().find(_T("My Exporter")) != std::_tstring::npos);
         Assert::IsTrue(x.AttemptSave());
         ExpectThrow<std::out_of_range>([&x] { std::rethrow_exception(x.GetCause()); });
      }

      TEST_METHOD(Operation_HasTheNameOfThePlugin)
      {
         std::_tstring name;
         PGS::CallPlugin(_T("My Exporter"), [&name] { name = WBFL::EAF::OperationScope::GetCurrent()->GetName(); });
         Assert::AreEqual(_T("Plug-in My Exporter"), name.c_str());
         Assert::IsTrue(WBFL::EAF::OperationScope::GetCurrent() == nullptr);
      }

      TEST_METHOD(TryPlugin_FailureIsAnAnswer)
      {
         Assert::IsTrue(PGS::TryPlugin(_T("Good"), [] {}));
         Assert::IsFalse(PGS::TryPlugin(_T("Bad"), [] { PGS_THROW_UNWIND(ExportFailed, _T("message")); }));
      }
   };
}
