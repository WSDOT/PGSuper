///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright Â© 1999-2026  Washington State Department of Transportation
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

#include "CppUnitTest.h"
#include <psgLib/PGSExceptions.h>
#include <EAF/Boundary.h>
#include <System/ExpectThrow.h>
#include <set>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using WBFL::System::ExpectThrow;
using WBFL::System::LogSeverity;

namespace PGSuperUnitTests
{
   TEST_CLASS(PGSExceptionsTests)
   {
   public:
      TEST_METHOD(RefusedInput_HasTheMessageAndTheContext)
      {
         const auto x = ExpectThrow<PGS::XInput>([] { PGS_THROW_INPUT(InvalidValue, _T("The span length must be greater than zero"), { {_T("span"), 2}, {_T("length"), -10.0} }); });
         Assert::IsTrue(x.GetReasonCode() == PGS::XInput::Reason::InvalidValue);
         Assert::AreEqual(_T("The span length must be greater than zero"), x.GetUserMessage().c_str());
         Assert::AreEqual(_T("2"), x.FindContextValue(_T("span"))->c_str());
         Assert::AreEqual(_T("-10"), x.FindContextValue(_T("length"))->c_str());
      }

      TEST_METHOD(Exception_HasTheFileThatThrew)
      {
         const auto x = ExpectThrow<PGS::XUnwind>([] { PGS_THROW_UNWIND(Unstable, _T("message")); });
         Assert::IsTrue(x.GetFile().find(_T("PGSExceptionsTests.cpp")) != std::_tstring::npos);
         Assert::IsTrue(0 < x.GetLine());
      }

      TEST_METHOD(ExceptionThrownInACatchBlock_KeepsTheCause)
      {
         const auto x = ExpectThrow<PGS::XUnwind>([] {
            try { PGS_THROW_INPUT(UnknownLibraryEntry, _T("first")); }
            catch (const PGS::XInput&) { PGS_THROW_UNWIND(AnalysisFailed, _T("second")); }
         });
         ExpectThrow<PGS::XInput>([&x] { std::rethrow_exception(x.GetCause()); });
      }

      TEST_METHOD(ExceptionThrownOutsideACatchBlock_HasNoCause)
      {
         const auto x = ExpectThrow<PGS::XUnwind>([] { PGS_THROW_UNWIND(AnalysisFailed, _T("message")); });
         Assert::IsTrue(x.GetCause() == nullptr);
      }

      TEST_METHOD(BothAreFailedRequestsForEAF)
      {
         ExpectThrow<WBFL::EAF::XUnwind>([] { PGS_THROW_INPUT(BridgeCantBeBuilt, _T("message")); });
         ExpectThrow<WBFL::EAF::XUnwind>([] { PGS_THROW_UNWIND(ModelHasErrors, _T("message")); });
      }

      TEST_METHOD(Boundary_GivesPGSupersMessage)
      {
         const auto failure = WBFL::EAF::Boundary::Run(_T("PGS.Test"), _T("test"), [] { PGS_THROW_UNWIND(ProjectCriteria, _T("Change the project criteria")); });
         Assert::IsTrue(failure.has_value());
         Assert::IsTrue(failure->Kind == WBFL::EAF::FailureKind::RequestFailed);
         Assert::AreEqual(_T("Change the project criteria"), failure->UserMessage.c_str());
      }

      TEST_METHOD(LogSeverity_IsWarningForRefusedInput)
      {
         Assert::IsTrue(PGS::XInput().GetLogSeverity() == LogSeverity::Warning);
      }

      TEST_METHOD(LogSeverity_IsErrorForAFailedRequestAndInfoForACancelledOne)
      {
         Assert::IsTrue(PGS::XUnwind(PGS::XUnwind::Reason::AnalysisFailed, _T(""), 0).GetLogSeverity() == LogSeverity::Error);
         Assert::IsTrue(PGS::XUnwind(PGS::XUnwind::Reason::Cancelled, _T(""), 0).GetLogSeverity() == LogSeverity::Info);
      }

      TEST_METHOD(ShutDown_OffersToSave)
      {
         const auto x = ExpectThrow<PGS::XShutDown>([] { PGS_THROW_SHUTDOWN(ComponentCreationFailed, _T("message")); });
         Assert::IsTrue(x.AttemptSave());
         Assert::AreEqual(_T("message"), x.GetUserMessage().c_str());
      }

      TEST_METHOD(EveryReasonHasItsOwnText)
      {
         CheckReasons<PGS::XInput>(3);
         CheckReasons<PGS::XUnwind>(8);
      }

   private:
      // reasons 0 to count-1 have different texts, and the next one has the default text
      template <class X>
      static void CheckReasons(int count)
      {
         std::set<std::_tstring> texts;
         for (int i = 0; i < count; i++)
         {
            const auto text = X(static_cast<typename X::Reason>(i), _T(""), 0).GetReasonText();
            Assert::IsFalse(text.starts_with(_T("reason ")), text.c_str());
            Assert::IsTrue(texts.insert(text).second, text.c_str());
         }
         Assert::IsTrue(X(static_cast<typename X::Reason>(count), _T(""), 0).GetReasonText().starts_with(_T("reason ")));
      }
   };
}
