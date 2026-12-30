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

// BoxBeamFactory2.cpp : Implementation of CBoxBeamFactory2
#include "stdafx.h"
#include "Beams.h"
#include "resource.h"


#include "BoxBeamFactory2.h"
#include "BoxBeamDistFactorEngineer.h"
#include <Beams/PsBeamLossEngineer.h>
#include <GeomModel\PrecastBeam.h>
#include <MathEx.h>
#include <sstream>
#include <algorithm>

#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include <PsgLib\BridgeDescription2.h>

#include <EAF/EAFStatusCenter.h>
#include <PgsExt\StatusItem.h>
#include <System\XStructuredLoad.h>

#include <GenericBridgeModel/GenericBridgeModel.h>
#include <Beams/SegmentFactory.h>
#include <Beams/HarpedStrandMoverFactory.h>

using namespace PGS::Beams;

INIT_BEAM_FACTORY_SINGLETON(BoxBeamFactory2)

BoxBeamFactory2::BoxBeamFactory2() : BoxBeamFactoryImpl()
{
   // Initialize with default values... This are not necessarily valid dimensions
   m_DimNames.emplace_back(_T("H1"));
   m_DimNames.emplace_back(_T("H2"));
   m_DimNames.emplace_back(_T("H3"));
   m_DimNames.emplace_back(_T("H4"));
   m_DimNames.emplace_back(_T("H5"));
   m_DimNames.emplace_back(_T("W1"));
   m_DimNames.emplace_back(_T("W2"));
   m_DimNames.emplace_back(_T("W3"));
   m_DimNames.emplace_back(_T("W4"));
   m_DimNames.emplace_back(_T("F1"));
   m_DimNames.emplace_back(_T("F2"));
   m_DimNames.emplace_back(_T("C1"));
   m_DimNames.emplace_back(_T("Jmax"));
   m_DimNames.emplace_back(_T("EndBlockLength"));

   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.5,WBFL::Units::Measure::Inch)); // H1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(16.0,WBFL::Units::Measure::Inch)); // H2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.5,WBFL::Units::Measure::Inch)); // H3
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 6.0,WBFL::Units::Measure::Inch)); // H4
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 6.0,WBFL::Units::Measure::Inch)); // H5
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // W1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(26.0,WBFL::Units::Measure::Inch)); // W2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 0.375,WBFL::Units::Measure::Inch));// W3
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 0.75,WBFL::Units::Measure::Inch)); // W4
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // F1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // F2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 0.0,WBFL::Units::Measure::Inch)); // C1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 1.0,WBFL::Units::Measure::Inch)); // Jmax
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 18.0,WBFL::Units::Measure::Inch)); // end block

   // SI Units
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H3
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H4
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H5
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W3
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W4
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // F1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // F2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Jmax
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // end block

   // US Units
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H3
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H4
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H5
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W3
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W4
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // F1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // F2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Jmax
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // end block
}

void BoxBeamFactory2::ValidateDimensions(const BeamFactory::Dimensions& dimensions,bool bSI,WBFL::System::ValidationReport& report) const
{
   Float64 H1, H2, H3, H4, H5, W1, W2, W3, W4, F1, F2, C1, J, endBlockLength;
   GetDimensions(dimensions,H1, H2, H3, H4, H5, W1, W2, W3, W4, F1, F2, C1, J, endBlockLength);

   if ( H1 <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("H1 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H2 <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("H2 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H3 <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("H3 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H4 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("H4 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H5 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("H5 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W1 <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("W1 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W2 <= 0.0 )
   {
      std::_tostringstream os;
      os << _T("W2 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W3 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("W3 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W4 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("W4 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W3 > W4 )
   {
      std::_tostringstream os;
      os << _T("W3 must be lesser or equal to W4");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F1 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("F1 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F2 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("F2 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( C1 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("C1 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( C1 >= H3 )
   {
      std::_tostringstream os;
      os << _T("C1 must be less than H3");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H1+H2+H3+TOLERANCE <= H4+H5 )
   {
      std::_tostringstream os;
      os << _T("H1+H2+H3 must be greater than or equal to H4+H5");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F1 > W2/2 )
   {
      std::_tostringstream os;
      os << _T("F1 must be less than W2/2");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F1 > H2/2 )
   {
      std::_tostringstream os;
      os << _T("F1 must be less than H2/2");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F2 > W2/2 )
   {
      std::_tostringstream os;
      os << _T("F2 must be less than W2/2");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F2 > H2/2 )
   {
      std::_tostringstream os;
      os << _T("F2 must be less than H2/2");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( J < 0.0 )
   {
      std::_tostringstream os;
      os << _T("Maximum joint size must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
}

void BoxBeamFactory2::SaveSectionDimensions(WBFL::System::IStructuredSave* pSave,const BeamFactory::Dimensions& dimensions) const
{
   pSave->BeginUnit(_T("AASHTOBoxBeamDimensions"),2.0);
   for ( const auto& name : m_DimNames)
   {
      Float64 value = GetDimension(dimensions,name);
      pSave->Property(name.c_str(),value);
   }
   pSave->EndUnit();
}

BeamFactory::Dimensions BoxBeamFactory2::LoadSectionDimensions(WBFL::System::IStructuredLoad* pLoad) const
{
   Float64 parent_version;
   if (pLoad->GetParentUnit() == _T("GirderLibraryEntry"))
   {
      parent_version = pLoad->GetParentVersion();
   }
   else
   {
      parent_version = pLoad->GetVersion();
   }


   BeamFactory::Dimensions dimensions;
   std::vector<std::_tstring>::iterator iter;

   Float64 dimVersion = 1.0;
   if ( 14 <= parent_version )
   {
      if (pLoad->BeginUnit(_T("AASHTOBoxBeamDimensions")))
      {
         dimVersion = pLoad->GetVersion();
      }
      else
      {
         THROW_LOAD(InvalidFileFormat, pLoad);
      }
   }

   for ( const auto& name : m_DimNames)
   {
      Float64 value;
      if (!pLoad->Property(name.c_str(), &value))
      {
         THROW_LOAD(InvalidFileFormat, pLoad);
      }

      dimensions.emplace_back(name,value);
   }

   if( dimVersion < 2 )
   {
      // A bug in the WBFL had F1 and F2 swapped. Version 2 fixes this
      auto itdF1(dimensions.end()), itdF2(dimensions.end());
      auto itd(dimensions.begin());
      auto itdend(dimensions.end());
      while(itd!=itdend)
      {
         const auto& dims = *itd;
         std::_tstring name = dims.first;

         if( name == _T("F1") )
         {
            itdF1 = itd;
         }
         else if ( name == _T("F2") )
         {
            itdF2 = itd;
         }

         itd++;
      }

      if (itdF1==dimensions.end() || itdF2==dimensions.end())
      {
         ATLASSERT(false); // should never happen F1 and F2 must be in list
      }
      else
      {
         // swap values
         Float64 F1val = itdF1->second;
         Float64 F2val = itdF2->second;

         itdF1->second = F2val;
         itdF2->second = F1val;
      }
   }


   if (14 <= parent_version && !pLoad->EndUnit())
   {
      THROW_LOAD(InvalidFileFormat, pLoad);
   }

   return dimensions;
}

std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> BoxBeamFactory2::CreateHarpedStrandMover(const BeamFactory::Dimensions& dimensions, Float64 Hg) const
{
   const Float64 depth = Hg < 0.0 ? GetDimension(dimensions, _T("H1")) + GetDimension(dimensions, _T("H2")) + GetDimension(dimensions, _T("H3")) : Hg;
   const Float64 width = GetDimension(dimensions, _T("W1")) - GetDimension(dimensions, _T("W4"));
   const Float64 Xweb = (GetDimension(dimensions, _T("W2")) + width) / 2;
   return CreateVerticalWebMover({ -Xweb, Xweb }, width, depth);
}

std::_tstring BoxBeamFactory2::GetImage() const
{
   return std::_tstring(_T("BoxBeam2.gif"));
}


CLSID BoxBeamFactory2::GetCLSID() const
{
   return CLSID_BoxBeam2Factory;
}

LPCTSTR BoxBeamFactory2::GetImageResourceName() const
{
   return _T("BOXBEAM2");
}

HICON  BoxBeamFactory2::GetIcon()  const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   return ::LoadIcon(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDI_BOXBEAM2) );
}

void BoxBeamFactory2::GetDimensions(const BeamFactory::Dimensions& dimensions,
                                    Float64& H1, 
                                    Float64& H2, 
                                    Float64& H3, 
                                    Float64& H4, 
                                    Float64& H5,
                                    Float64& W1, 
                                    Float64& W2, 
                                    Float64& W3, 
                                    Float64& W4, 
                                    Float64& F1, 
                                    Float64& F2, 
                                    Float64& C1,
                                    Float64& J,
                                    Float64& endBlockLength) const
{
   H1 = GetDimension(dimensions,_T("H1"));
   H2 = GetDimension(dimensions,_T("H2"));
   H3 = GetDimension(dimensions,_T("H3"));
   H4 = GetDimension(dimensions,_T("H4"));
   H5 = GetDimension(dimensions,_T("H5"));
   W1 = GetDimension(dimensions,_T("W1"));
   W2 = GetDimension(dimensions,_T("W2"));
   W3 = GetDimension(dimensions,_T("W3"));
   W4 = GetDimension(dimensions,_T("W4"));
   F1 = GetDimension(dimensions,_T("F1"));
   F2 = GetDimension(dimensions,_T("F2"));
   C1 = GetDimension(dimensions,_T("C1"));
   J  = GetDimension(dimensions,_T("Jmax"));
   endBlockLength  = GetDimension(dimensions,_T("EndBlockLength"));
}

void BoxBeamFactory2::GetAllowableSpacingRange(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedDeckType sdt, pgsTypes::SupportedBeamSpacing sbs, Float64* minSpacing, Float64* maxSpacing) const
{
   *minSpacing = 0.0;
   *maxSpacing = 0.0;

   Float64 gw = GetBeamWidth(dimensions, pgsTypes::metStart);

   if ( sdt == pgsTypes::sdtCompositeCIP || sdt == pgsTypes::sdtCompositeSIP )
   {
      if(sbs == pgsTypes::sbsUniform || sbs == pgsTypes::sbsGeneral)
      {
         *minSpacing = gw;
         *maxSpacing = MAX_GIRDER_SPACING;
      }
      else
      {
         ATLASSERT(false); // shouldn't get here
      }
   }
   else
   {
      if (sbs == pgsTypes::sbsUniformAdjacent || sbs == pgsTypes::sbsGeneralAdjacent)
      {
         // for this spacing type, we have joint spacing... spacing range is the range of joint width
         Float64 J  = GetDimension(dimensions,_T("Jmax"));

         *minSpacing = 0;
         *maxSpacing = J;
      }
      else
      {
         ATLASSERT(false); // shouldn't get here
      }
   }
}

bool BoxBeamFactory2::IsShearKey(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType) const
{
   return false;
}

void BoxBeamFactory2::GetShearKeyAreas(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const
{
   *uniformArea = 0.0;
   *areaPerJoint = 0.0;
}

bool BoxBeamFactory2::HasLongitudinalJoints() const
{
   return false;
}

bool BoxBeamFactory2::IsLongitudinalJointStructural(pgsTypes::SupportedDeckType deckType,pgsTypes::AdjacentTransverseConnectivity connectivity) const
{
   return false;
}

Float64 BoxBeamFactory2::GetBeamWidth(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   Float64 W1 = GetDimension(dimensions,_T("W1"));
   Float64 W2 = GetDimension(dimensions,_T("W2"));

   return W2 + 2*W1; 
}

void BoxBeamFactory2::GetBeamTopWidth(const BeamFactory::Dimensions& dimensions, pgsTypes::MemberEndType endType, Float64* pLeftWidth, Float64* pRightWidth) const
{
   Float64 W1 = GetDimension(dimensions, _T("W1"));
   Float64 W2 = GetDimension(dimensions, _T("W2"));
   Float64 W3 = GetDimension(dimensions, _T("W3"));
   Float64 W4 = GetDimension(dimensions, _T("W4"));

   Float64 top = 2*(W1-W4+W3) + W2;
   top /= 2.0;

   *pLeftWidth = top;
   *pRightWidth = top;
}

void BoxBeamFactory2::DimensionBeam(const BeamFactory::Dimensions& dimensions, WBFL::Geometry::BoxBeam& beam) const
{
   Float64 H1, H2, H3, H4, H5, W1, W2, W3, W4, F1, F2, C1, J, endBlockLength;
   GetDimensions(dimensions, H1, H2, H3, H4, H5, W1, W2, W3, W4, F1, F2, C1, J, endBlockLength);

   Float64 ht = H1 + H2 + H3;

   beam.SetH1(H1);
   beam.SetH2(H2);
   beam.SetH3(H3);
   beam.SetH4(H4);

   if (0.0 < H4)
   {
      beam.SetH5(W4 - W3); // 45 deg chamfer
   }
   else
   {
      beam.SetH5(0.0); // 45 deg chamfer
   }

   beam.SetH6(W4);
   beam.SetH7(ht - H5 - H4);
   beam.SetW1(W4 - W3);
   beam.SetW2(W1 - W4);
   beam.SetW3(W2);
   beam.SetW4(W4);
   beam.SetF1(F1);
   beam.SetF2(F2);
   beam.SetC1(C1);

   __super::DimensionBeam(dimensions, beam);
}
