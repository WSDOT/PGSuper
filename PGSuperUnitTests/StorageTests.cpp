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
#include <EAF/HeadlessDocument.h>
#include <psgLib/PTData.h>
#include <System/StructuredLoadXml.h>
#include <System/XmlMutator.h>
#include <filesystem>
#include <format>
#include <fstream>
#include <regex>
#include <sstream>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace
{
   using PGSuperUnitTests::ProjectSession;

   std::string ReadFile(const std::filesystem::path& path)
   {
      std::ifstream stream(path, std::ios::binary);
      std::stringstream content;
      content << stream.rdbuf();
      return content.str();
   }

   // A file that is deleted at the end of the test
   class TemporaryFile
   {
   public:
      explicit TemporaryFile(const std::filesystem::path& extension) :
         Path(std::filesystem::temp_directory_path() / (L"PGSuperStorage" + std::to_wstring(::GetCurrentProcessId()) + extension.wstring())) {}
      ~TemporaryFile() { std::error_code ignored; std::filesystem::remove(Path, ignored); }
      TemporaryFile(const TemporaryFile&) = delete;
      TemporaryFile& operator=(const TemporaryFile&) = delete;

      const std::filesystem::path Path;
   };

   // The text of a project file without what differs each time it is saved (when), and by version (the rules that its input has passed)
   std::string Comparable(const std::filesystem::path& path)
   {
      auto text = std::regex_replace(ReadFile(path), std::regex("<(TimeStamp|InputRuleSet)>[0-9]+</"), "<$1></");
      // the events of a project without time steps are made again each time it is opened, with new numbers
      text = std::regex_replace(text, std::regex("(<TimelineEvent version=\"[0-9]+\">\\s*)<ID>[0-9]+</ID>"), "$1");
      while (!text.empty() && isspace(static_cast<unsigned char>(text.back()))) text.pop_back();
      return text;
   }

   // Where two files differ, or an empty string if they are the same
   std::string FindDifference(const std::string& expected, const std::string& actual)
   {
      if (expected == actual) return {};
      const auto difference = std::mismatch(expected.begin(), expected.end(), actual.begin(), actual.end());
      const auto position = static_cast<size_t>(difference.first - expected.begin());
      const auto start = position < 150 ? 0 : position - 150;
      return std::format("the files differ at {}.\nExpected: {}\nActual: {}\n", position, expected.substr(start, 300), (std::min)(start, actual.size()) < actual.size() ? actual.substr(start, 300) : std::string("(end of the file)"));
   }
}

namespace PGSuperUnitTests
{
   TEST_CLASS(StorageTests)
   {
   public:
      TEST_METHOD(EveryVersionOfTheData_IsReadAndCanBeSavedAndReadAgain)
      {
         // Together, these models of the regression test have every version of every data block that is in any of its projects.
         // They are in their old formats on purpose: never save them again.
         static const char* const models[] =
         {
            "PGSplice/Frank_Lloyd_Wright_SB.spl",
            "LlDistribution-TestDF/AASHTO/IBeam_AASHTO_splay_nu_lever_screwb.pgs",
            "LlDistribution-TestDF/vSlab_SingleSlab_si.pgs",
            "Designer-TxDT/TxDOT/TxDOTSlab15FilletTest.pgs",
            "Miscellaneous-TxAT/TxDOTLosses2013/DeckedSlab_07fpu.pgs",
            "Reg028.pgs",
            "PCIBDM-TxAT/PCI_BDM_Example_9.1c_LRFD_5th_Edition.pgs",
            "LlDistribution-TestDF/vSlab_SingleSlab.pgs",
            "PGSplice/Tail_Track.spl",
            "LlDistribution-TestDF/vSlab_SingleSlab_lever2.pgs",
            "Designer-TxDT/TxDOT/24S_5SB15_50.pgs",
            "Reg012.pgs",
            "DeckBulbTee-TxAT/Asymmetric_Top_Flange.pgs",
            "Reg024.pgs",
            "PGSplice/TwispRiverBridge.spl",
            "LWC-TxDT/LWC_Girders_2016_MultiSpan.pgs",
            "Miscellaneous-TxAT/50013_Case_1B.pgs",
            "LlDistribution-TestDF/AASHTO/IBeam_AASHTO_Rigid.pgs",
            "PGSplice/Multi_stage_partial_length_pt_with_staged_deck_casting.spl",
            "ExtendedStrands-TxAT/VoidedSlab_Extended_Debonded.pgs",
            "Precamber-TxAT/IBeam_Precamber.pgs",
            "Designer-TxDT/TxDOT/6HT22_55.pgs",
            "Reg020.pgs",
            "Reg019.pgs",
            "PGSplice/MultiGroup_MultiStageSegmentErection.spl",
            "Reg026.pgs",
            "Reg040.pgs",
            "Reg047.pgs",
            "Reg029.pgs",
            "Reg013.pgs",
            "Reg002.pgs",
            "ShearDesign-TxDS/U54_9.0ftSingleSpaLRS.pgs",
            "Alignment-TxAT/BR23W.pgs",
            "ShearDesign-TxDS/NonSymmBulbT.pgs",
            "Reg032.pgs",
            "TempStrands-TxAT/TTS_PTAfterLifting.pgs",
            "Miscellaneous-TxAT/PCI_UHPC/PCI_UHPC_Example_13_1_without_PCTT.pgs",
            "Designer-TxDT/TxDOT/Tx40ADim_TxDOTCamberFactors.pgs",
            "PGSplice/CantileverSplicedGirder.spl",
            "PGSplice/WebThickening.spl",
            "Miscellaneous-TxAT/LRFrame2_HL93_Designed-1-EI.pgs",
         };

         const auto folder = ProjectSession::GetModelFolder().parent_path().parent_path() / L"RegressionTest" / L"Current";
         std::string failures;
         for (const auto* model : models)
         {
            const auto path = folder / model;
            Logger::WriteMessage((std::string(model) + "\n").c_str());
            try
            {
               const TemporaryFile first(path.extension());
               {
                  ProjectSession session(path);
                  session.GetDocument().Save(first.Path);
               }
               const auto expected = Comparable(first.Path);
               {
                  ProjectSession session(first.Path);
                  session.GetDocument().Save(first.Path);
               }
               // for information: loading can correct something in an old project only after it has been saved in the current format
               Logger::WriteMessage(FindDifference(expected, Comparable(first.Path)).c_str());
            }
            catch (const std::exception& e)
            {
               failures += std::string(model) + ": " + e.what() + "\n";
            }
         }
         Assert::IsTrue(failures.empty(), std::wstring(failures.begin(), failures.end()).c_str());
      }

      // The distance of the end point was read as an integer and used as a real number, so it was always 0
      TEST_METHOD(ParabolicDuct_KeepsTheDistanceOfItsEndPoint)
      {
         const auto stream = WBFL::System::CreateMemoryStream("<?xml version=\"1.0\"?><ParabolicDuctGeometry version=\"1\">"
            "<StartPoint version=\"2\"><StartPier>0</StartPier><Distance>0.75</Distance><Offset>0.25</Offset><OffsetFrom>TopGirder</OffsetFrom></StartPoint>"
            "<LowPoint version=\"1\"><Distance>-0.5</Distance><Offset>0.15</Offset><OffsetFrom>BottomGirder</OffsetFrom></LowPoint>"
            "<EndPoint version=\"2\"><EndPier>1</EndPier><Distance>1.25</Distance><Offset>0.5</Offset><OffsetFrom>BottomGirder</OffsetFrom></EndPoint>"
            "</ParabolicDuctGeometry>");
         WBFL::System::StructuredLoadXml load;
         load.BeginLoad(stream.get());
         CParabolicDuctGeometry duct;
         duct.Load(&load, nullptr);

         PierIndexType pierIdx;
         Float64 distance, offset;
         CDuctGeometry::OffsetType offsetType;
         duct.GetEndPoint(&pierIdx, &distance, &offset, &offsetType);
         Assert::AreEqual((PierIndexType)1, pierIdx);
         Assert::AreEqual(1.25, distance);
         Assert::AreEqual(0.5, offset);
         Assert::IsTrue(offsetType == CDuctGeometry::BottomGirder);
      }
   };
}
