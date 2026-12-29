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

#include "..\WSDOTAgent\StdAfx.h"
#include "CppUnitTest.h"
#include <psgLib/PrecastSegmentData.h>
#include <LRFD/StrandPool.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
// The segments have no girder or library entry: the rules don't need them

namespace PGSuperUnitTests
{
   TEST_CLASS(PrecastSegmentDataTests)
   {
   public:
      TEST_METHOD(PretensionedTemporaryStrands_ArentValidInAPrecamberedGirder)
      {
         Assert::IsFalse(Segment(0.1, 4, pgsTypes::ttsPretensioned).IsTemporaryStrandUsageValid());
      }

      TEST_METHOD(PretensionedTemporaryStrands_ArentValidWithPrecamberDown)
      {
         Assert::IsFalse(Segment(-0.1, 4, pgsTypes::ttsPretensioned).IsTemporaryStrandUsageValid());
      }

      TEST_METHOD(PretensionedTemporaryStrands_AreValidWithoutPrecamber)
      {
         Assert::IsTrue(Segment(0.0, 4, pgsTypes::ttsPretensioned).IsTemporaryStrandUsageValid());
      }

      TEST_METHOD(TemporaryStrandUsage_DoesntMatterWithoutTemporaryStrands)
      {
         Assert::IsTrue(Segment(0.1, 0, pgsTypes::ttsPretensioned).IsTemporaryStrandUsageValid());
      }

      TEST_METHOD(PostTensionedTemporaryStrands_AreValidInAPrecamberedGirder)
      {
         for (auto usage : { pgsTypes::ttsPTBeforeLifting, pgsTypes::ttsPTAfterLifting, pgsTypes::ttsPTBeforeShipping })
         {
            Assert::IsTrue(Segment(0.1, 4, usage).IsTemporaryStrandUsageValid());
         }
      }

      TEST_METHOD(Correction_PostTensionsTheStrandsBeforeLifting)
      {
         auto segment = Segment(0.1, 4, pgsTypes::ttsPretensioned);
         Assert::IsTrue(segment.CorrectTemporaryStrandUsage());
         Assert::IsTrue(segment.Strands.GetTemporaryStrandUsage() == pgsTypes::ttsPTBeforeLifting);
         Assert::AreEqual((StrandIndexType)4, segment.Strands.GetStrandCount(pgsTypes::Temporary));
      }

      TEST_METHOD(Correction_LeavesValidInputAlone)
      {
         auto segment = Segment(0.1, 4, pgsTypes::ttsPTBeforeShipping);
         Assert::IsFalse(segment.CorrectTemporaryStrandUsage());
         Assert::IsTrue(segment.Strands.GetTemporaryStrandUsage() == pgsTypes::ttsPTBeforeShipping);
      }

      TEST_METHOD(Validation_ReportsTheRule)
      {
         Check(_T("PGS.Segment.TemporaryStrandUsage"), Segment(0.1, 4, pgsTypes::ttsPretensioned));
      }

      TEST_METHOD(Validation_FindsNothingInAValidSegment)
      {
         Check(_T(""), Segment(0.1, 4, pgsTypes::ttsPTBeforeLifting));
         Check(_T(""), CPrecastSegmentData()); // a new segment
      }

      TEST_METHOD(ConcreteValues_MustBePositive)
      {
         CheckChange(_T("PGS.Concrete.Fci PGS.Concrete.Fc PGS.Concrete.FciNotMoreThanFc"), [](auto& s) { s.Material.Concrete.Fc = -1; s.Material.Concrete.Fci = 0; });
         CheckChange(_T("PGS.Concrete.WeightDensity"), [](auto& s) { s.Material.Concrete.WeightDensity = 0; });
         CheckChange(_T("PGS.Concrete.StrengthDensity"), [](auto& s) { s.Material.Concrete.StrengthDensity = 0; });
      }

      TEST_METHOD(Modulus_IsCheckedOnlyIfItIsInput)
      {
         CheckChange(_T(""), [](auto& s) { s.Material.Concrete.bUserEc = false; s.Material.Concrete.Ec = 0; s.Material.Concrete.bUserEci = false; s.Material.Concrete.Eci = 0; });
         CheckChange(_T("PGS.Concrete.Ec"), [](auto& s) { s.Material.Concrete.bUserEc = true; s.Material.Concrete.Ec = 0; });
         CheckChange(_T("PGS.Concrete.Eci"), [](auto& s) { s.Material.Concrete.bUserEci = true; s.Material.Concrete.Eci = 0; });
      }

      TEST_METHOD(InitialStrength_CantBeMoreThanTheFinalStrength)
      {
         CheckChange(_T(""), [](auto& s) { s.Material.Concrete.Fci = s.Material.Concrete.Fc; });
         CheckChange(_T("PGS.Concrete.FciNotMoreThanFc"), [](auto& s) { s.Material.Concrete.Fci = 1.1 * s.Material.Concrete.Fc; });
         CheckChange(_T(""), [](auto& s) { s.Material.Concrete.Fc = 48263300; s.Material.Concrete.Fci = 48263301.05219; }); // 7 ksi, as in old files
         CheckChange(_T(""), [](auto& s) { s.Material.Concrete.bHasInitial = false; s.Material.Concrete.Fci = 1.1 * s.Material.Concrete.Fc; });
      }

      // The other strength is calculated, so the saved value can be an old one
      TEST_METHOD(StrengthAtTimeOfLoading_ChecksOnlyTheStrengthThatWasInput)
      {
         auto input = [](bool isInitial, Float64 fci, Float64 fc) { return [=](auto& s) { auto& c = s.Material.Concrete; c.bBasePropertiesOnInitialValues = isInitial; c.Fci = fci; c.Fc = fc; }; };
         CheckChange(_T(""), input(true, 12.6, 5.0), true);
         CheckChange(_T(""), input(false, 12.6, 5.0), true);
         CheckChange(_T(""), input(true, 5.0, 0.0), true);
         CheckChange(_T(""), input(false, 0.0, 5.0), true);
         CheckChange(_T("PGS.Concrete.Fci"), input(true, 0.0, 5.0), true);
         CheckChange(_T("PGS.Concrete.Fc"), input(false, 5.0, 0.0), true);
         CheckChange(_T("PGS.Concrete.FciNotMoreThanFc"), input(true, 12.6, 5.0), false); // both are used
      }

      // Reference values: 0.75 = t/(a + b t) with a + 28 b = 28, and 0.75 = exp(s(1 - sqrt(28/t))), solved by hand
      TEST_METHOD(StrengthCurve_GoesThroughBothStrengths)
      {
         auto concrete = Concrete(3.75, 5.0);
         const auto fitted = concrete.FitStrengthCurve(7);
         Assert::IsTrue(fitted.ACI && fitted.CEBFIP);
         Assert::AreEqual(28.0 / 9.0, WBFL::Units::ConvertFromSysUnits(concrete.A, WBFL::Units::Measure::Day), 1e-9);
         Assert::AreEqual(8.0 / 9.0, concrete.B, 1e-9);
         Assert::AreEqual(0.2876820724, concrete.S, 1e-9); // -ln 0.75
      }

      TEST_METHOD(StrengthCurve_FittedAgain_KeepsTheStrengths)
      {
         using Model = PrestressLossCriteria::TimeDependentConcreteModelType;
         for (auto model : { Model::AASHTO, Model::ACI209, Model::CEBFIP })
         {
            for (bool isInitial : { true, false })
            {
               auto concrete = Concrete(3.75, 5.0);
               concrete.FitStrengthCurve(1);
               auto expected = Concrete(3.75, 5.0);
               expected.FitStrengthCurve(7);
               expected.bBasePropertiesOnInitialValues = concrete.bBasePropertiesOnInitialValues = isInitial;

               (isInitial ? concrete.Fc : concrete.Fci) *= 1.1; // calculated from the old curve at another age
               Assert::IsTrue(concrete.IsStrengthCurveFittedForAnotherAge(7, model));
               Assert::IsTrue(concrete.RefitStrengthCurve(7, model));
               Assert::AreEqual(expected.A, concrete.A, 1e-6 * expected.A);
               Assert::AreEqual(expected.B, concrete.B, 1e-9);
               Assert::AreEqual(expected.S, concrete.S, 1e-9);
               Assert::AreEqual(expected.Fci, concrete.Fci, 1e-6 * expected.Fci);
               Assert::AreEqual(expected.Fc, concrete.Fc, 1e-6 * expected.Fc);
               Assert::IsFalse(concrete.RefitStrengthCurve(7, model)); // nothing left to do
            }
         }
      }

      // as for a deck: the dialog has a strength at another age for the fit, but it isn't saved
      TEST_METHOD(StrengthCurve_IsFittedAgainWithoutAnInitialStrength)
      {
         auto concrete = Concrete(3.75, 5.0);
         concrete.FitStrengthCurve(3);
         concrete.bHasInitial = false;
         concrete.Fci = 1;
         Assert::IsTrue(concrete.RefitStrengthCurve(7, PrestressLossCriteria::TimeDependentConcreteModelType::ACI209));
         Assert::AreEqual(8.0 / 9.0, concrete.B, 1e-9);
         Assert::AreEqual(5.0, concrete.Fc);
         Assert::AreEqual(1.0, concrete.Fci);
      }

      TEST_METHOD(StrengthCurve_ThatCantBeFitted_StaysAsItWas)
      {
         const auto original = Concrete(3.75, 5.0);
         for (auto age : { 0.0, 28.0, 56.0 })
         {
            auto concrete = original;
            const auto fitted = concrete.FitStrengthCurve(age);
            Assert::IsFalse(fitted.ACI || fitted.CEBFIP);
            Assert::IsTrue(original == concrete);
         }

         auto concrete = original;
         auto fitted = concrete.FitStrengthCurve(21.5); // more than 75% of 28 days
         Assert::IsFalse(fitted.ACI);
         Assert::IsTrue(fitted.CEBFIP);

         concrete = original;
         concrete.bHasInitial = false;
         fitted = concrete.FitStrengthCurve(7);
         Assert::IsFalse(fitted.ACI || fitted.CEBFIP);
      }

      TEST_METHOD(UHPC_HasTheLeastStrengthOfItsSpecification)
      {
         auto uhpc = [](pgsTypes::ConcreteType type, Float64 ksi) { return [=](auto& s) { auto& c = s.Material.Concrete; c.Type = type; c.Fc = WBFL::Units::ConvertToSysUnits(ksi, WBFL::Units::Measure::KSI); c.ftcr = 1; c.ftloc = 1; }; };
         CheckChange(_T(""), uhpc(pgsTypes::PCI_UHPC, 17.4));
         CheckChange(_T("PGS.Concrete.MinFcPCIUHPC"), uhpc(pgsTypes::PCI_UHPC, 17.3));
         CheckChange(_T(""), uhpc(pgsTypes::UHPC, 18.0));
         CheckChange(_T("PGS.Concrete.MinFcUHPC"), uhpc(pgsTypes::UHPC, 17.9));
         CheckChange(_T("PGS.Concrete.CrackingNotMoreThanLocalization"), [&](auto& s) { uhpc(pgsTypes::UHPC, 20.0)(s); s.Material.Concrete.ftcr = 2; });
      }

      TEST_METHOD(SupportPoints_CanBeCodesOrDistances)
      {
         CheckChange(_T(""), [](auto& s) { s.HandlingData.LeftReleasePoint = -1; s.HandlingData.RightReleasePoint = -2; s.HandlingData.LeftStoragePoint = -1; s.HandlingData.RightStoragePoint = 0.5; });
         CheckChange(_T("PGS.Handling.ReleasePoint"), [](auto& s) { s.HandlingData.LeftReleasePoint = -0.5; });
         CheckChange(_T("PGS.Handling.StoragePoint"), [](auto& s) { s.HandlingData.RightStoragePoint = -2; });
         CheckChange(_T("PGS.Handling.LeftLiftPoint"), [](auto& s) { s.HandlingData.LeftLiftPoint = -1; });
         CheckChange(_T("PGS.Handling.RightLiftPoint"), [](auto& s) { s.HandlingData.RightLiftPoint = -1; });
         CheckChange(_T("PGS.Handling.LeadingOverhang"), [](auto& s) { s.HandlingData.LeadingSupportPoint = -1; });
         CheckChange(_T("PGS.Handling.TrailingOverhang"), [](auto& s) { s.HandlingData.TrailingSupportPoint = -1; });
      }

      TEST_METHOD(Dimensions_CantBeLessThanZero)
      {
         CheckChange(_T("PGS.Segment.EndBlockLength"), [](auto& s) { s.EndBlockLength[pgsTypes::metStart] = -1; });
         CheckChange(_T("PGS.Segment.EndBlockTransition"), [](auto& s) { s.EndBlockTransitionLength[pgsTypes::metEnd] = -1; });
         CheckChange(_T("PGS.Segment.EndBlockWidth"), [](auto& s) { s.EndBlockWidth[pgsTypes::metEnd] = -1; });
         CheckChange(_T("PGS.Segment.WebThickeningWidth"), [](auto& s) { s.WebThickeningWidth = -1; });
         CheckChange(_T("PGS.Segment.WebThickeningLength"), [](auto& s) { s.WebThickeningLength = -1; });
         CheckChange(_T("PGS.Segment.WebThickeningTransition"), [](auto& s) { s.WebThickeningTransitionLength = -1; });
         CheckChange(_T(""), [](auto& s) { s.TopFlangeThickeningType = pgsTypes::tftNone; s.TopFlangeThickening = -1; });
         CheckChange(_T("PGS.Segment.TopFlangeThickening"), [](auto& s) { s.TopFlangeThickeningType = pgsTypes::tftEnds; s.TopFlangeThickening = -1; });
      }

      TEST_METHOD(Lengths_MustFitInTheSegment)
      {
         CheckLengths(_T(""), {}, [](auto&) {});
         CheckLengths(_T("PGS.Segment.EndBlockLengths"), {}, [](auto& s) { s.EndBlockLength = { 10.0, 10.0 }; });
         CheckLengths(_T("PGS.Segment.VariationLengths"), {}, [](auto& s) { s.SetVariationType(pgsTypes::svtLinear); s.SetVariationParameters(pgsTypes::sztLeftPrismatic, 20.1, 1, 1); });
         CheckLengths(_T("PGS.Handling.ReleasePointInHalf"), {}, [](auto& s) { s.HandlingData.RightReleasePoint = 10; });
         CheckLengths(_T("PGS.Handling.StoragePointInHalf"), {}, [](auto& s) { s.HandlingData.LeftStoragePoint = 10; });
      }

      TEST_METHOD(WebThickening_MustEndBeforeTheNearerEndOfTheSegment)
      {
         auto thicken = [](Float64 length, Float64 transition) { return [=](auto& s) { s.WebThickeningWidth = 0.3; s.WebThickeningLength = length; s.WebThickeningTransitionLength = transition; }; };
         CheckLengths(_T(""), 5.0, thicken(3, 1.9));
         CheckLengths(_T("PGS.Segment.WebThickeningFits"), 5.0, thicken(3, 2)); // the start is nearer
         CheckLengths(_T("PGS.Segment.WebThickeningFits"), 15.0, thicken(3, 2)); // the end is nearer
         CheckLengths(_T(""), {}, thicken(3, 2)); // no pier, so the web isn't thickened
         CheckLengths(_T("PGS.Segment.WebThickeningAndEndBlock"), 5.0, [&](auto& s) { thicken(3, 1)(s); s.EndBlockLength[pgsTypes::metStart] = 1.5; });
      }

      TEST_METHOD(JackingForce_IsFromZeroToTheUltimateStrength)
      {
         auto force = [](Float64 factor, bool isCalculated) { return [=](auto& s) {
            auto& strands = s.Strands;
            strands.SetHarpedStraightNstrands(10, 0);
            const auto* pMaterial = strands.GetStrandMaterial(pgsTypes::Straight);
            strands.IsPjackCalculated(pgsTypes::Straight, isCalculated);
            strands.SetPjack(pgsTypes::Straight, factor * 10 * pMaterial->GetNominalArea() * pMaterial->GetUltimateStrength());
         }; };
         CheckChange(_T(""), force(0.0, false));
         CheckChange(_T(""), force(1.0, false));
         CheckChange(_T("PGS.Strands.JackingForce"), force(1.01, false));
         CheckChange(_T("PGS.Strands.JackingForce"), force(-0.01, false));
         CheckChange(_T(""), force(1.01, true)); // it is calculated, so this value isn't used
         CheckChange(_T(""), [&](auto& s) { force(1.0, false)(s); s.Strands.SetHarpedStraightNstrands(0, 0); }); // there are no strands
      }

      // One force is input for all the permanent strands. It is divided between the straight and harped strands.
      TEST_METHOD(JackingForce_OfTheTotalNumberOfStrandsIsCheckedAsOne)
      {
         auto force = [](Float64 straight, Float64 harped) { return [=](auto& s) {
            auto& strands = s.Strands;
            strands.SetTotalPermanentNstrands(20, 10, 10);
            const auto* pMaterial = strands.GetStrandMaterial(pgsTypes::Straight);
            const auto ultimate = 10 * pMaterial->GetNominalArea() * pMaterial->GetUltimateStrength();
            strands.IsPjackCalculated(pgsTypes::Permanent, false);
            strands.SetPjack(pgsTypes::Straight, straight * ultimate);
            strands.SetPjack(pgsTypes::Harped, harped * ultimate);
         }; };
         CheckChange(_T(""), force(1.2, 0.8));
         CheckChange(_T("PGS.Strands.JackingForce"), force(1.2, 0.9));
      }

      TEST_METHOD(StraightAndHarpedStrands_HaveTheSameGrade)
      {
         auto grades = [](StrandIndexType nHarped) { return [=](auto& s) {
            using Strand = WBFL::Materials::PsStrand;
            s.Strands.SetHarpedStraightNstrands(10, nHarped);
            const auto* pPool = WBFL::LRFD::StrandPool::GetInstance();
            s.Strands.SetStrandMaterial(pgsTypes::Straight, pPool->FindStrand(Strand::Grade::Gr1860, Strand::Type::LowRelaxation, Strand::Coating::None, Strand::Size::D1270));
            s.Strands.SetStrandMaterial(pgsTypes::Harped, pPool->FindStrand(Strand::Grade::Gr1725, Strand::Type::LowRelaxation, Strand::Coating::None, Strand::Size::D1270));
         }; };
         CheckChange(_T("PGS.Strands.SameGradeAndType"), grades(10));
         CheckChange(_T(""), grades(0)); // there are no harped strands
      }

      TEST_METHOD(DebondLengths_AreTogetherLessThanTheSegment)
      {
         auto debond = [](Float64 start, Float64 end, bool isSymmetric) { return [=](auto& s) {
            CDebondData data;
            data.strandTypeGridIdx = 0;
            data.Length = { start, end };
            s.Strands.SetDebonding(pgsTypes::Straight, { data });
            s.Strands.IsSymmetricDebond(isSymmetric);
         }; };
         CheckLengths(_T(""), {}, debond(12, 7.9, false));
         CheckLengths(_T("PGS.Strands.DebondLength"), {}, debond(12, 8, false));
         CheckLengths(_T("PGS.Strands.DebondLength"), {}, debond(-1, 8, false));
         CheckLengths(_T(""), {}, debond(9, 50, true)); // the second length isn't used
         CheckLengths(_T("PGS.Strands.DebondLength"), {}, debond(10, 0, true));
      }

      TEST_METHOD(HarpPoints_AreOnTheSegment)
      {
         auto harp = [](Float64 x, pgsTypes::StrandType type) { return [=](auto& s) {
            CStrandRow row;
            row.m_StrandType = type;
            row.m_nStrands = 2;
            s.Strands.SetStrandDefinitionType(pgsTypes::sdtDirectRowInput);
            s.Strands.AddStrandRow(row);
            s.Strands.SetHarpPoints(0, x, x, 0);
         }; };
         CheckLengths(_T(""), {}, harp(20, pgsTypes::Harped));
         CheckLengths(_T("PGS.Strands.HarpPoints"), {}, harp(20.1, pgsTypes::Harped));
         CheckLengths(_T(""), {}, harp(-0.4, pgsTypes::Harped)); // less than zero is a fraction of the length
         CheckLengths(_T("PGS.Strands.HarpPoints"), {}, harp(-1.1, pgsTypes::Harped));
         CheckLengths(_T(""), {}, harp(20.1, pgsTypes::Straight)); // there are no harped strands
      }

   private:
      static CConcreteMaterial Concrete(Float64 fci, Float64 fc)
      {
         CConcreteMaterial concrete;
         concrete.bHasInitial = true;
         concrete.Fci = fci;
         concrete.Fc = fc;
         return concrete;
      }

      // the rules that are broken, in one text
      static std::_tstring Rules(const WBFL::System::ValidationReport& report)
      {
         std::_tstring rules;
         for (const auto& entry : report.GetEntries())
         {
            Assert::IsTrue(entry.Severity == WBFL::System::ValidationSeverity::Error);
            rules += (rules.empty() ? _T("") : _T(" ")) + entry.Rule;
         }
         return rules;
      }

      static void Check(LPCTSTR rules, const CPrecastSegmentData& segment, bool isStrengthAtTimeOfLoadingUsed = false)
      {
         WBFL::System::ValidationReport report;
         segment.Validate(isStrengthAtTimeOfLoadingUsed, report);
         Assert::AreEqual(rules, Rules(report).c_str());
      }

      template <class F> static void CheckChange(LPCTSTR rules, F change, bool isStrengthAtTimeOfLoadingUsed = false)
      {
         CPrecastSegmentData segment;
         change(segment);
         Check(rules, segment, isStrengthAtTimeOfLoadingUsed);
      }

      // a segment that is 20 long
      template <class F> static void CheckLengths(LPCTSTR rules, std::optional<Float64> pierLocation, F change)
      {
         CPrecastSegmentData segment;
         change(segment);
         WBFL::System::ValidationReport report;
         segment.ValidateLengths(20.0, pierLocation, report);
         Assert::AreEqual(rules, Rules(report).c_str());
      }

      static CPrecastSegmentData Segment(Float64 precamber, StrandIndexType nTemporaryStrands, pgsTypes::TTSUsage usage)
      {
         CPrecastSegmentData segment;
         segment.Precamber = precamber;
         segment.Strands.SetTemporaryNstrands(nTemporaryStrands);
         segment.Strands.SetTemporaryStrandUsage(usage);
         return segment;
      }
   };
}
