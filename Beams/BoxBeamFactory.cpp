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

// BoxBeamFactory.cpp : Implementation of CBoxBeamFactory
#include "stdafx.h"
#include "Beams.h"
#include "resource.h"



#include "BoxBeamFactory.h"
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

INIT_BEAM_FACTORY_SINGLETON(BoxBeamFactory)

BoxBeamFactory::BoxBeamFactory() : BoxBeamFactoryImpl()
{
   // Initialize with default values... This are not necessarily valid dimensions
   m_DimNames.emplace_back(_T("H1"));
   m_DimNames.emplace_back(_T("H2"));
   m_DimNames.emplace_back(_T("H3"));
   m_DimNames.emplace_back(_T("H4"));
   m_DimNames.emplace_back(_T("H5"));
   m_DimNames.emplace_back(_T("H6"));
   m_DimNames.emplace_back(_T("H7"));
   m_DimNames.emplace_back(_T("W1"));
   m_DimNames.emplace_back(_T("W2"));
   m_DimNames.emplace_back(_T("W3"));
   m_DimNames.emplace_back(_T("W4"));
   m_DimNames.emplace_back(_T("F1"));
   m_DimNames.emplace_back(_T("F2"));
   m_DimNames.emplace_back(_T("C1"));
   m_DimNames.emplace_back(_T("Jmax"));
   m_DimNames.emplace_back(_T("ShearKeyDepth"));
   m_DimNames.emplace_back(_T("EndBlockLength"));
   m_DimNames.emplace_back(_T("FlushExteriorFace"));

   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // H1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(29.5,WBFL::Units::Measure::Inch)); // H2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // H3
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 4.0,WBFL::Units::Measure::Inch)); // H4
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // H5
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // H6
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(17.0,WBFL::Units::Measure::Inch)); // H7
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 3.0,WBFL::Units::Measure::Inch)); // W1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // W2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits(27.75,WBFL::Units::Measure::Inch));// W3
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // W4
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // F1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 5.0,WBFL::Units::Measure::Inch)); // F2
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 0.75,WBFL::Units::Measure::Inch)); // C1
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 1.0,WBFL::Units::Measure::Inch)); // Jmax
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 0.0,WBFL::Units::Measure::Inch)); // shear key
   m_DefaultDims.emplace_back(WBFL::Units::ConvertToSysUnits( 12.0,WBFL::Units::Measure::Inch)); // end block
   m_DefaultDims.emplace_back(0); // FlushExteriorFace

   // SI Units
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H3
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H4
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H5
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H6
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // H7
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W3
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // W4
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // F1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // F2
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // C1
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // Jmax
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // shear key
   m_DimUnits[0].emplace_back(&WBFL::Units::Measure::Millimeter); // end block
   m_DimUnits[0].emplace_back((const WBFL::Units::Length*)BFDIMUNITBOOLEAN); // FlushExteriorFace

   // US Units
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H3
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H4
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H5
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H6
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // H7
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W3
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // W4
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // F1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // F2
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // C1
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // Jmax
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // shear key
   m_DimUnits[1].emplace_back(&WBFL::Units::Measure::Inch); // end block
   m_DimUnits[1].emplace_back((const WBFL::Units::Length*)BFDIMUNITBOOLEAN); // FlushExteriorFace
}

void BoxBeamFactory::ValidateDimensions(const BeamFactory::Dimensions& dimensions,bool bSI,WBFL::System::ValidationReport& report) const
{
   Float64 H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength;
   bool bFlushExteriorFace;
   GetDimensions(dimensions,H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength, bFlushExteriorFace);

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
      os << _T("H5 must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H5 == 0.0 && W1 > 0.0)
   {
      std::_tostringstream os;
      os << _T("W1 must be zero if H5 is zero");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( W1 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("W1 must be a positive value");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H6 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("H6 must be zero or greater");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H6 == 0.0 && W4 > 0.0)
   {
      std::_tostringstream os;
      os << _T("W4 must be zero if H6 is zero");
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

   if ( H7 < 0.0 )
   {
      std::_tostringstream os;
      os << _T("H7 must be a positive value");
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

   if ( W4 <= 0.0 && H6 > 0.0 )
   {
      std::_tostringstream os;
      os << _T("W4 must be a positive value if H6 is positive");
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

   if ( C1 >= H7 )
   {
      std::_tostringstream os;
      os << _T("C1 must be less than H7");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( H1+H2+H3+TOLERANCE <= H4+H5+H6+H7 )
   {
      std::_tostringstream os;
      os << _T("H1+H2+H3 must be greater than or equal to H4+H5+H6+H7");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }

   if ( F1 > W3/2 )
   {
      std::_tostringstream os;
      os << _T("F1 must be less than W3/2");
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

   if ( F2 > W3/2 )
   {
      std::_tostringstream os;
      os << _T("F2 must be less than W3/2");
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

   if ( shearKeyDepth > H1+H2+H3+TOLERANCE )
   {
      std::_tostringstream os;
      os << _T("Shear Key Depth must be less than total section depth");
      report.AddError(_T("PGS.Beams.Dimensions"), os.str());
      return;
   }
}

void BoxBeamFactory::SaveSectionDimensions(WBFL::System::IStructuredSave* pSave,const BeamFactory::Dimensions& dimensions) const
{
   pSave->BeginUnit(_T("BoxBeamDimensions"),5.0);
   for( const auto& name : m_DimNames)
   {
      Float64 value = GetDimension(dimensions,name);
      pSave->Property(name.c_str(),value);
   }
   pSave->EndUnit();
}

BeamFactory::Dimensions BoxBeamFactory::LoadSectionDimensions(WBFL::System::IStructuredLoad* pLoad) const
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

   // In Feb,2008 we created version 10.0 which updated the flawed dimensioning for box beams. This update completely
   // rearranged all box dimensions. 
   if ( parent_version < 10.0 )
   {
      // ordering of old dimensions
      const long NDMS=17;
      //                            0    1    2    3    4    5    6    7    8    9   10   11   12   13   14   15   16
      LPCTSTR box_dims[NDMS]={_T("H1"),_T("H2"),_T("H3"),_T("H4"),_T("H5"),_T("H6"),_T("H7"),_T("H8"),_T("W1"),_T("W2"),_T("W3"),_T("W4"),_T("W5"),_T("F1"),_T("F2"),_T("C1"),_T("Jmax")};
      Float64 dim_vals[NDMS];
      for (long id=0; id<NDMS; id++)
      {
         if ( !pLoad->Property(box_dims[id],&(dim_vals[id])) )
         {
            std::_tstring name(box_dims[id]);
            if ( parent_version < 9.0 && name == _T("Jmax"))
            {
               dim_vals[id] = 0.0;
            }
            else if ( parent_version < 3.0 && (name == _T("C1") || name == _T("C2") ) )
            {
               dim_vals[id] = 0.0;
            }
            else
            {
               THROW_LOAD(InvalidFileFormat,pLoad);
            }
         }
      } // end for loop

      // check that redundant dimensions matched up in old section
      // H1 == H6+H7+H8
      ATLASSERT( ::IsEqual(dim_vals[0], dim_vals[5]+dim_vals[6]+dim_vals[7]) );
      // W1-2*W4 == W2-2*W3
      ATLASSERT( ::IsEqual(dim_vals[8]-2*dim_vals[11], dim_vals[9]-2*dim_vals[10]) );

      // Now we have values in old format, convert to new. 
      // Refer to BoxBeam.vsd visio file in documentation for mapping
      Float64 H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J;

      // H1 = H8
      H1 = dim_vals[7];

      // H2 = H7
      H2 = dim_vals[6];

      // H3 = H6
      H3 = dim_vals[5];

      // H4 = H5
      H4 = dim_vals[4];

      // H5 = H4
      H5 = dim_vals[3];

      // H6 = H3
      H6 = dim_vals[2];

      // H7 = H2
      H7 = dim_vals[1];

      // W1 = W4
      W1 = dim_vals[11];

      // W2 = (W1-2*W4-W5)/2
      W2 = (dim_vals[8] - 2*dim_vals[11] - dim_vals[12])/2.0;

      // W3 = W5
      W3 = dim_vals[12];

      // W4 = W3
      W4 = dim_vals[10];

      // F1 and F2 - a bug found in the WBFL in 10/2011 requires these to be swapped
      F1 = dim_vals[14];
      F2 = dim_vals[13];

      // the rest map 1-1
      C1 = dim_vals[15];
       J = dim_vals[16];

      // now we can set our local dimensions
      dimensions.emplace_back(_T("H1"),H1);
      dimensions.emplace_back(_T("H2"),H2);
      dimensions.emplace_back(_T("H3"),H3);
      dimensions.emplace_back(_T("H4"),H4);
      dimensions.emplace_back(_T("H5"),H5);
      dimensions.emplace_back(_T("H6"),H6);
      dimensions.emplace_back(_T("H7"),H7);
      dimensions.emplace_back(_T("W1"),W1);
      dimensions.emplace_back(_T("W2"),W2);
      dimensions.emplace_back(_T("W3"),W3);
      dimensions.emplace_back(_T("W4"),W4);
      dimensions.emplace_back(_T("F1"),F1);
      dimensions.emplace_back(_T("F2"),F2);
      dimensions.emplace_back(_T("C1"),C1);
      dimensions.emplace_back(_T("Jmax"),J);

      dimensions.emplace_back(_T("ShearKeyDepth"),0.0);
      dimensions.emplace_back(_T("EndBlockLength"),0.0);
      dimensions.emplace_back(_T("FlushExteriorFace"),0);
   }
   else
   {
      Float64 dimVersion = 1.0;
      if ( 14 <= parent_version )
      {
         if (pLoad->BeginUnit(_T("BoxBeamDimensions")))
         {
            dimVersion = pLoad->GetVersion();
         }
         else
         {
            THROW_LOAD(InvalidFileFormat, pLoad);
         }
      }

      for( const auto& name : m_DimNames)
      {
         Float64 value;
         if ( !pLoad->Property(name.c_str(),&value) )
         {
            // failed to read dimension value...
            
            // if this is before dimension data block versio 2 and the
            // dimension is Jmax, the fail to read is expected
            if ( dimVersion < 2 && parent_version < 9.0 && name == _T("Jmax") )
            {
               value = 0.0; // set the default value
            }
            else if ( dimVersion < 2 && parent_version < 3.0 && name == _T("C1") )
            {
               value = 0.0;
            }
            // Added shear key and end block in version 3
            else if ( dimVersion < 3 && name == _T("ShearKeyDepth") )
            {
               value = 0.0;
            }
            else if ( dimVersion < 3 && name == _T("EndBlockLength") )
            {
               value = 0.0;
            }
            else if ( dimVersion < 5 && name == _T("FlushExteriorFace") )
            {
               value = 0;  // old versions did not flush exterior face or have option
            }
            else
            {
               THROW_LOAD(InvalidFileFormat,pLoad);
            }
         }

         dimensions.emplace_back( name,value );
      }

      if( dimVersion < 4 )
      {
         // A bug in the WBFL had F1 and F2 swapped. Version 4 fixes this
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
   }
   return dimensions;
}

std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> BoxBeamFactory::CreateHarpedStrandMover(const BeamFactory::Dimensions& dimensions, Float64 Hg) const
{
   const Float64 depth = Hg < 0.0 ? GetDimension(dimensions, _T("H1")) + GetDimension(dimensions, _T("H2")) + GetDimension(dimensions, _T("H3")) : Hg;
   const Float64 width = GetDimension(dimensions, _T("W2"));
   const Float64 Xweb = (GetDimension(dimensions, _T("W3")) + width) / 2;
   return CreateVerticalWebMover({ -Xweb, Xweb }, width, depth);
}

std::_tstring BoxBeamFactory::GetImage() const
{
   return std::_tstring(_T("BoxBeam.gif"));
}


CLSID BoxBeamFactory::GetCLSID() const
{
   return CLSID_BoxBeamFactory;
}

LPCTSTR BoxBeamFactory::GetImageResourceName() const
{
   return _T("BoxBeam");
}

HICON  BoxBeamFactory::GetIcon()  const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   return ::LoadIcon(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDI_BOXBEAM) );
}

void BoxBeamFactory::GetDimensions(const BeamFactory::Dimensions& dimensions,
                                    Float64& H1, 
                                    Float64& H2, 
                                    Float64& H3, 
                                    Float64& H4, 
                                    Float64& H5,
                                    Float64& H6, 
                                    Float64& H7, 
                                    Float64& W1, 
                                    Float64& W2, 
                                    Float64& W3, 
                                    Float64& W4, 
                                    Float64& F1, 
                                    Float64& F2, 
                                    Float64& C1,
                                    Float64& J,
                                    Float64& shearKeyDepth,
                                    Float64& endBlockLength,
                                    bool& bFlushExteriorFace) const
{
   H1 = GetDimension(dimensions,_T("H1"));
   H2 = GetDimension(dimensions,_T("H2"));
   H3 = GetDimension(dimensions,_T("H3"));
   H4 = GetDimension(dimensions,_T("H4"));
   H5 = GetDimension(dimensions,_T("H5"));
   H6 = GetDimension(dimensions,_T("H6"));
   H7 = GetDimension(dimensions,_T("H7"));
   W1 = GetDimension(dimensions,_T("W1"));
   W2 = GetDimension(dimensions,_T("W2"));
   W3 = GetDimension(dimensions,_T("W3"));
   W4 = GetDimension(dimensions,_T("W4"));
   F1 = GetDimension(dimensions,_T("F1"));
   F2 = GetDimension(dimensions,_T("F2"));
   C1 = GetDimension(dimensions,_T("C1"));
   J  = GetDimension(dimensions,_T("Jmax"));
   shearKeyDepth   = GetDimension(dimensions,_T("ShearKeyDepth"));
   endBlockLength  = GetDimension(dimensions,_T("EndBlockLength"));

   Float64 tmp = GetDimension(dimensions,_T("FlushExteriorFace"));
   bFlushExteriorFace = tmp != 0;
}

void BoxBeamFactory::GetAllowableSpacingRange(const BeamFactory::Dimensions& dimensions,pgsTypes::SupportedDeckType sdt,  pgsTypes::SupportedBeamSpacing sbs, Float64* minSpacing, Float64* maxSpacing) const
{
   *minSpacing = 0.0;
   *maxSpacing = 0.0;

   Float64 W1 = GetDimension(dimensions,_T("W1"));
   Float64 W2 = GetDimension(dimensions,_T("W2"));
   Float64 W3 = GetDimension(dimensions,_T("W3"));
   Float64 W4 = GetDimension(dimensions,_T("W4"));
   Float64 J  = GetDimension(dimensions,_T("Jmax"));

   // girder width is max of top and bottom width
   Float64 gwt = 2*(W1+W2) + W3;
   Float64 gwb = 2*(W4+W2) + W3;

   Float64 gw = Max(gwt,gwb);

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
         *minSpacing = 0;
         *maxSpacing = J;
      }
      else
      {
         ATLASSERT(false); // shouldn't get here
      }
   }
}

bool BoxBeamFactory::IsShearKey(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType) const
{
   bool is_key;

   switch( spacingType )
   {
   case pgsTypes::sbsUniformAdjacent:
   case pgsTypes::sbsGeneralAdjacent:
      {
      Float64 sk = GetDimension(dimensions,_T("ShearKeyDepth"));
      is_key = sk > 0.0;
      }
      break;
   default:
      is_key = false;
   }

   return is_key;
}

// Free function to compute area of a horizontally chopped inverted triangle
// as shown below
//                       W
//    |----------------------------------
//    | ********w******** | ********   /
//    |h***************** | ****   /
//    | ***************** | ** /
//  H |-------------------|/
//    |                /
//    |           /
//    |      /
//    | /
//    V
//
//   Triangle above of Height (H) and Width (W). Want area chopped at depth (h)
Float64 AreaChoppedTriangle(Float64 W, Float64 H, Float64 h)
{
   ATLASSERT(h>=0.0 && h<=H);
   ATLASSERT(H>0.0);

   Float64 w = W * (1-h/H); // width of rectanglar part

   return w*h + (W-w)*h/2.0;
}

void BoxBeamFactory::GetShearKeyAreas(const BeamFactory::Dimensions& dimensions, pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const
{
   *uniformArea = 0.0;
   *areaPerJoint = 0.0;

   if (!IsShearKey(dimensions, spacingType))
   {
      return;
   }

   Float64 H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength;
   bool bFlushExteriorFace;
   GetDimensions(dimensions,H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength, bFlushExteriorFace);

   if (shearKeyDepth==0.0)
   {
      return;
   }

   // NOTE: To understand what is going on here, refer to figures in BoxBeam.vsd for descriptions 
   //       of shear key area regions and variables
   Float64 Htotal = H1 + H2 + H3;
   Float64 HW = Htotal - (H4 + H5 + H6 + H7);

   // First compute uniform area that occurs when beams have zero joint spacing. This is done for 
   // each of the three comparisons of W4 and W1.
   // Walk down section from top to bottom until shear key depth is depleted...
   if (W4>W1)
   {
      // Bottom flange wider than top (Case 1)
      // 5 sections to deal with
      Float64 A1(0.0), A2(0.0), A3(0.0), A4(0.0), A5(0.0);
      Float64 Hreg = shearKeyDepth; // shear key remaining from top of current section
      Float64 h;
      if (Hreg > 0.0)
      {
         h = Min(Hreg, H4);
         A1 = (W4-W1) * h;

         Hreg -= H4;
         if (Hreg > 0.0)
         {
            h = Min(Hreg, H5);
            A2 = (W4-W1) * h;
            A3 = W1*h / 2.0;

            Hreg -= H5;
            if (Hreg > 0.0)
            {
               h = Min(Hreg, HW);
               A4 = W4 * h;

               Hreg -= HW;
               if (Hreg > 0.0)
               {
                  if (Hreg < H6)
                     A5 = AreaChoppedTriangle(W4, H6, Hreg);
                  else
                     A5 = W4 * H6 / 2.0;
               }
            }
         }
      }

      *uniformArea = A1 + A2 + A3 + A4 + A5;
   }
   else if (W4<W1)
   {
      // Top wider than bottom (Case 2)
      // 5 sections to deal with
      Float64 A1(0.0), A2(0.0), A3(0.0), A4(0.0), A5(0.0);
      Float64 Hreg = shearKeyDepth - H4; // shear key remaining from top of current section
      Float64 h;
      if (Hreg > 0.0)
      {
         h = Min(Hreg, H5);
         A1 = W1 * h / 2.0;

         Hreg -= H5;
         if (Hreg > 0.0)
         {
            h = Min(Hreg, HW);
            A2 = W1 * h;

            Hreg -= HW;
            if (Hreg > 0.0)
            {
               h = Min(Hreg, H6);
               A3 = (W1-W4) * h;
               A4 = AreaChoppedTriangle(W4, H6, h);

               Hreg -= H6;
               if (Hreg > 0.0)
               {
                  h = Min(Hreg, H7);
                  A5 = (W1-W4)*h;
               }
            }
         }
      }

      *uniformArea = A1 + A2 + A3 + A4 + A5;

   }
   else // (W4==W1)
   {
      // Flange widths are equal (Case 3) - 3 sections to deal with
      Float64 A1(0.0), A2(0.0), A3(0.0);
      Float64 Hreg = shearKeyDepth - H4; // shear key remaining from top of current section
      Float64 h;
      if (Hreg > 0.0)
      {
         h = Min(Hreg, H5);
         A1 = W1 * h / 2.0;

         Hreg -= H5;
         if (Hreg > 0.0)
         {
            h = Min(Hreg, HW);
            A2 = W1 * h;

            Hreg -= HW;
            if (Hreg > 0.0)
            {
               if (Hreg<H6)
                  A3 = AreaChoppedTriangle(W1, H6, Hreg);
               else
                  A3 = W1 * H6 / 2.0;
            }
         }
      }

      *uniformArea = A1 + A2 + A3;
   }

   // Next pick up area of bottom chamfer
   Float64 hc1 = shearKeyDepth - Htotal + C1;
   if (hc1>0.0)
   {
      *uniformArea += hc1*C1/2.0;
   }

   // Lastly, compute portion of shear key area per joint spacing
   *areaPerJoint = shearKeyDepth;
}

bool BoxBeamFactory::HasLongitudinalJoints() const
{
   return false;
}

bool BoxBeamFactory::IsLongitudinalJointStructural(pgsTypes::SupportedDeckType deckType,pgsTypes::AdjacentTransverseConnectivity connectivity) const
{
   return false;
}

Float64 BoxBeamFactory::GetBeamWidth(const BeamFactory::Dimensions& dimensions,pgsTypes::MemberEndType endType) const
{
   Float64 W1 = GetDimension(dimensions,_T("W1"));
   Float64 W2 = GetDimension(dimensions,_T("W2"));
   Float64 W3 = GetDimension(dimensions,_T("W3"));
   Float64 W4 = GetDimension(dimensions,_T("W4"));

   Float64 top = 2*(W1+W2) + W3;

   Float64 bot = 2*(W4+W2) + W3;

   return Max(top,bot);
}

void BoxBeamFactory::GetBeamTopWidth(const BeamFactory::Dimensions& dimensions, pgsTypes::MemberEndType endType, Float64* pLeftWidth, Float64* pRightWidth) const
{
   Float64 W1 = GetDimension(dimensions, _T("W1"));
   Float64 W2 = GetDimension(dimensions, _T("W2"));
   Float64 W3 = GetDimension(dimensions, _T("W3"));

   Float64 top = 2 * (W1 + W2) + W3;
   top /= 2.0;

   *pLeftWidth = top;
   *pRightWidth = top;
}

void BoxBeamFactory::DimensionBeam(const BeamFactory::Dimensions& dimensions, WBFL::Geometry::BoxBeam& beam) const
{
   Float64 H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength;
   bool bFlushExteriorFace;
   GetDimensions(dimensions,H1, H2, H3, H4, H5, H6, H7, W1, W2, W3, W4, F1, F2, C1, J, shearKeyDepth, endBlockLength, bFlushExteriorFace);

   beam.SetH1(H1);
   beam.SetH2(H2);
   beam.SetH3(H3);
   beam.SetH4(H4);
   beam.SetH5(H5);
   beam.SetH6(H6);
   beam.SetH7(H7);
   beam.SetW1(W1);
   beam.SetW2(W2);
   beam.SetW3(W3);
   beam.SetW4(W4);
   beam.SetF1(F1);
   beam.SetF2(F2);
   beam.SetC1(C1);

   __super::DimensionBeam(dimensions, beam);
}

bool BoxBeamFactory::ExcludeExteriorBeamShearKeys(const BeamFactory::Dimensions& dimensions) const
{
   Float64 tmp = GetDimension(dimensions,_T("FlushExteriorFace"));
   return tmp != 0;
}