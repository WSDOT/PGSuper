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

// Opens project files that aren't right. A file comes from outside of the program: whatever is in it, the program either opens it or
// refuses it with a load error or a message for the user. It never crashes, and a failed attempt leaves nothing behind.

#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include "ProjectSession.h"
#include <PsgLib/PGSExceptions.h>
#include <EAF/EAFExceptions.h>
#include <System/XmlMutator.h>
#include <System/XStructuredLoad.h>
#include <System/StructuredLoadXml.h>
#include <WBFLTools/StructuredStorageShim.h>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace
{
   using PGSuperUnitTests::ProjectSession;

   std::string ReadModel(const char* model)
   {
      std::ifstream stream(ProjectSession::GetModelFolder() / model, std::ios::binary);
      std::stringstream content;
      content << stream.rdbuf();
      return content.str();
   }

   // A project file that is deleted at the end of the test
   class TemporaryFile
   {
   public:
      explicit TemporaryFile(const char* model) :
         m_Path(std::filesystem::temp_directory_path() / std::format("PGSuperDamagedFile{}{}", GetCurrentProcessId(), std::filesystem::path(model).extension().string())) {}
      ~TemporaryFile() { std::error_code ignored; std::filesystem::remove(m_Path, ignored); }
      TemporaryFile(const TemporaryFile&) = delete;
      TemporaryFile& operator=(const TemporaryFile&) = delete;

      const std::filesystem::path& Write(const std::string& xml) const { std::ofstream(m_Path, std::ios::binary) << xml; return m_Path; }

   private:
      std::filesystem::path m_Path;
   };

   // Replaces the first occurrence of text after the first occurrence of after
   std::string Replace(std::string xml, const std::string& after, const std::string& text, const std::string& replacement)
   {
      const auto start = xml.find(after);
      Assert::AreNotEqual(std::string::npos, start, L"the model has changed");
      const auto position = xml.find(text, start);
      Assert::AreNotEqual(std::string::npos, position, L"the model has changed");
      return xml.replace(position, text.size(), replacement);
   }

   // Opens the damaged copy of a model, which must be refused with a load error. Returns the error's text.
   std::string OpenRefused(const char* model, const std::string& xml)
   {
      const TemporaryFile file(model);
      std::string message;
      try
      {
         ProjectSession session(file.Write(xml));
      }
      catch (const WBFL::System::XStructuredLoad& e)
      {
         message = e.what();
      }
      Assert::IsFalse(message.empty(), L"the file must be refused with a load error");
      return message;
   }

   void AssertContains(const std::string& message, const std::string& text)
   {
      Assert::IsTrue(message.find(text) != std::string::npos, std::wstring(message.begin(), message.end()).c_str());
   }

   // Opens damaged copies of a model. The seed makes them the same in each run.
   void OpenDamagedCopies(const char* model, Uint32 seed, Uint32 first = 0, Uint32 count = 25) // each takes about 0.1 s
   {
      const WBFL::System::XmlMutator mutator(ReadModel(model));
      const TemporaryFile file(model);
      std::string failures;
      for (Uint32 i = first; i < first + count; i++)
      {
         const auto mutation = mutator.Mutate(seed, i);
         Logger::WriteMessage((mutation.Description + "\n").c_str()); // the last one in the log is the one that crashed
         try
         {
            ProjectSession session(file.Write(mutation.Xml));
         }
         catch (const WBFL::System::XStructuredLoad&) {} // refused
         catch (const WBFL::EAF::XDocumentFile&) {}
         catch (const PGS::XInput&) {}
         catch (const WBFL::EAF::XUnwind&) {} // refused with a message for the user
         catch (const std::exception& e)
         {
            failures += mutation.Description + ": " + e.what() + "\n";
         }
      }
      Assert::IsTrue(failures.empty(), std::wstring(failures.begin(), failures.end()).c_str());
   }
}

namespace PGSuperUnitTests
{
   TEST_CLASS(DamagedFileTests)
   {
   public:
      TEST_METHOD(DamagedCopies_SimpleSpan) { OpenDamagedCopies("SimpleSpan.pgs", 1); }
      TEST_METHOD(DamagedCopies_TimeStep) { OpenDamagedCopies("TimeStep.pgs", 2); }
      TEST_METHOD(DamagedCopies_SplicedGirder) { OpenDamagedCopies("SplicedGirder.spl", 3); }
      TEST_METHOD(DamagedCopies_RibbedGirders) { OpenDamagedCopies("RibbedGirders.pgs", 4); }
      TEST_METHOD(DamagedCopies_BoxBeams) { OpenDamagedCopies("BoxBeamsWithOverlay.pgs", 5); }
      TEST_METHOD(DamagedCopies_KdotHauling) { OpenDamagedCopies("KdotHauling.pgs", 6); }

      // Damaged copies that crashed the program when this test was written (or ended with an error that says nothing to the user). The numbers
      // are the seed and the index of the change. If a model is replaced, they stand for other changes: then find new ones or remove them.
      TEST_METHOD(DamagedCopies_ThatOnceCrashed)
      {
         struct { const char* Model; Uint32 Seed; Uint32 Index; } const copies[]{
            { "TimeStep.pgs", 1, 205 },               // two segments have the same ID, so one isn't in the timeline
            { "TimeStep.pgs", 1, 339 },               // the girder isn't in the library
            { "SplicedGirder.spl", 1, 269 },          // a segment that isn't in the timeline
            { "SplicedGirder.spl", 2, 82 },           // text of the project properties is missing
            { "BoxBeamsWithOverlay.pgs", 5, 67 },     // the fill order without the strands
            { "BoxBeamsWithOverlay.pgs", 5, 306 },    // the girder isn't in the library
            { "RibbedGirders.pgs", 8, 115 },          // the connection isn't in the library
            { "RibbedGirders.pgs", 8, 486 },          // the barrier isn't in the library
            { "RibbedGirders.pgs", 22, 341 },         // a deck without edge points
            { "KdotHauling.pgs", 14, 342 },           // the rating criteria aren't in the library
            { "KdotHauling.pgs", 14, 491 },           // strands of a kind that doesn't exist
            { "KdotHauling.pgs", 24, 373 },           // deck bars without a spacing
            { "KdotHauling.pgs", 24, 558 },           // piers at the same station
         };
         for (const auto& copy : copies) OpenDamagedCopies(copy.Model, copy.Seed, copy.Index, 1);
      }

      // The value of the property that was read before was used, without a message
      TEST_METHOD(MissingProperty_IsRefusedWithItsNameAndPlace)
      {
         const auto message = OpenRefused("SplicedGirder.spl", Replace(
            Replace(ReadModel("SplicedGirder.spl"), "<PTData", "<NumStrands>", "<NumStrands_>"), "<NumStrands_>", "</NumStrands>", "</NumStrands_>"));
         AssertContains(message, "property = NumStrands");
         AssertContains(message, "GirderGroups");
      }

      // A loader that uses one variant for all properties got the number of the property before as the address of the text
      TEST_METHOD(MissingText_IsEmptyAndNotTheValueBefore)
      {
         const auto stream = WBFL::System::CreateMemoryStream("<?xml version=\"1.0\"?><Root version=\"1.0\"><Number>42</Number></Root>");
         WBFL::System::StructuredLoadXml load;
         load.BeginLoad(stream.get());
         Assert::IsTrue(load.BeginUnit(_T("Root")));
         const CComPtr<::IStructuredLoad> pLoad = WBFL::Tools::WrapAsCom(&load);

         CComVariant var;
         var.vt = VT_I4;
         WBFL::Tools::ReadRequired(pLoad, _T("Number"), &var);
         Assert::AreEqual(42L, var.lVal);

         var.vt = VT_BSTR;
         Assert::IsTrue(FAILED(pLoad->get_Property(_T("Text"), &var)));
         Assert::IsTrue(var.bstrVal == nullptr);
         Assert::ExpectException<WBFL::System::XStructuredLoad>([&] { WBFL::Tools::ReadRequired(pLoad, _T("Text"), &var); });
      }

      // These crashed
      TEST_METHOD(CriteriaNotInTheLibrary_IsRefused)
      {
         const auto xml = ReadModel("SimpleSpan.pgs");
         const std::string begin("<Spec>");
         const auto start = xml.find(begin);
         Assert::AreNotEqual(std::string::npos, start, L"the model has changed");
         const auto name = xml.substr(start, xml.find('<', start + 1) - start);
         AssertContains(OpenRefused("SimpleSpan.pgs", Replace(xml, begin, name, begin + "Unknown")), "not found = Unknown");
      }

      TEST_METHOD(FillOrderOfAStrandThatIsNotThere_IsRefused)
      {
         const auto xml = ReadModel("KdotHauling.pgs");
         const std::string begin("<LocalSortOrder>");
         const auto start = xml.find(begin);
         Assert::AreNotEqual(std::string::npos, start, L"the model has changed");
         const auto order = xml.substr(start, xml.find('<', start + 1) - start);
         OpenRefused("KdotHauling.pgs", Replace(xml, begin, order, begin + "9999"));
      }
   };
}
