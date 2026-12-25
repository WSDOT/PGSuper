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

// The moment Capacity Details report was contributed by BridgeSight Inc.

#include "StdAfx.h"
#include <Reporting\CrackedSectionChapterBuilder.h>
#include <Reporting\CrackedSectionReportSpecification.h>

#include <IFace/Tools.h>
#include <EAF/EAFReportManager.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace\CrackedSection.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\GirderLabel.h>

#include <PGSuperColors.h>

#include <algorithm>

using namespace WBFL::Reporter;
//#include "Helpers.h"


static const COLORREF BACKGROUND_COLOR  = WHITE;
static const COLORREF VOID_COLOR        = WHITE;
static const COLORREF COMPRESSION_COLOR = RED;
static const COLORREF TENSION_COLOR     = BLUE;


CCrackedSectionChapterBuilder::CCrackedSectionChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

CCrackedSectionChapterBuilder::~CCrackedSectionChapterBuilder(void)
{
   std::vector<std::_tstring>::iterator iter;
   for ( iter = m_TemporaryImageFiles.begin(); iter != m_TemporaryImageFiles.end(); iter++ )
   {
      std::_tstring file = *iter;
      ::DeleteFile( file.c_str() );
   }
}

LPCTSTR CCrackedSectionChapterBuilder::GetName() const
{
   return TEXT("Cracked Section Computation Details");
}

Chapter* CCrackedSectionChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   USES_CONVERSION;

   auto pSpec = std::dynamic_pointer_cast<const CCrackedSectionReportSpecification>(pRptSpec);
   pgsPointOfInterest poi = pSpec->GetPOI();
   bool bPositiveMoment = pSpec->IsPositiveMoment();

   auto pBroker = pSpec->GetBroker();

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);
   Paragraph* pPara = new Paragraph;
   (*pChapter) << pPara;

   GET_IFACE2(pBroker,ICrackedSection,pCrackedSection);
   const CRACKEDSECTIONDETAILS* pCSD = pCrackedSection->GetCrackedSectionDetails(poi,bPositiveMoment);

   /////////////////////////////////////
   INIT_UV_PROTOTYPE( AreaUnitValue,   area,   pDisplayUnits->GetAreaUnit(),         false );
   INIT_UV_PROTOTYPE( LengthUnitValue, cg,     pDisplayUnits->GetComponentDimUnit(), false);
   INIT_UV_PROTOTYPE( StressUnitValue, stress, pDisplayUnits->GetModEUnit(),       false);
   INIT_UV_PROTOTYPE( MomentUnitValue, moment, pDisplayUnits->GetSmallMomentUnit(),       true);
   INIT_UV_PROTOTYPE( ForceUnitValue,  force,  pDisplayUnits->GetGeneralForceUnit(), true );
   INIT_UV_PROTOTYPE( LengthUnitValue, dist,   pDisplayUnits->GetComponentDimUnit(), true );
   INIT_UV_PROTOTYPE( rptPointOfInterest, location, pDisplayUnits->GetSpanLengthUnit(), true );
   INIT_UV_PROTOTYPE( Length4UnitValue, momI, pDisplayUnits->GetMomentOfInertiaUnit(), true);

#pragma Reminder("UPDATE: assuming precast girder bridge")
   const CSegmentKey& segmentKey = poi.GetSegmentKey();
   GET_IFACE2(pBroker, IPointOfInterest, pPoi);
   CSpanKey spanKey;
   Float64 Xspan;
   pPoi->ConvertPoiToSpanPoint(poi, &spanKey, &Xspan);
   GirderIndexType gdrIdx = segmentKey.girderIndex;

   location.PrefixAttributes(false); // put the attributes after the location

   //// Results
   (*pPara) << (bPositiveMoment ? _T("Positive Moment") : _T("Negative Moment")) << rptNewLine;
   (*pPara) << _T("Span ") << LABEL_SPAN(spanKey.spanIndex) << _T(" Girder ") << LABEL_GIRDER(gdrIdx) << rptNewLine;
   (*pPara) << _T("Location from Left Support ") << location.SetValue(POI_SPAN, poi) << rptNewLine;
   (*pPara) << _T("Depth to neutral axis, c = ") << dist.SetValue(pCSD->c) << rptNewLine;
   (*pPara) << _T("Cracked section moment of inertia, ") << Sub2(_T("I"),_T("cr")) << _T(" = ") << momI.SetValue(pCSD->Icr) << rptNewLine;

   if (pCSD->CrackedSectionSolution == nullptr)
   {
      return pChapter; // there isn't any concrete at this location so there is nothing else to show
   }

   // Image
   pPara = new Paragraph(StyleManager::GetHeadingStyle());
   (*pChapter) << pPara;
   (*pPara) << _T("Cracked Section Analysis") << rptNewLine;

   pPara = new Paragraph;
   (*pChapter) << pPara;
   Image* pImage = CreateImage(*pCSD->CrackedSectionSolution,bPositiveMoment);
   (*pPara) << pImage << rptNewLine << rptNewLine;

   // Table
   Table* pTable = StyleManager::CreateDefaultTable(7,_T(""));
   (*pPara) << pTable << rptNewLine;

   ColumnIndexType col = 0;
   (*pTable)(0,col++) << _T("Slice");
   (*pTable)(0,col++) << COLHDR(_T("Area"),AreaUnitTag,pDisplayUnits->GetAreaUnit());
   (*pTable)(0,col++) << COLHDR(Sub2(_T("Y"),_T("cg")), LengthUnitTag,pDisplayUnits->GetComponentDimUnit());
   (*pTable)(0,col++) << COLHDR(Sub2(_T("E"),_T("fg")), StressUnitTag, pDisplayUnits->GetModEUnit());
   (*pTable)(0,col++) << COLHDR(Sub2(_T("E"),_T("bg")), StressUnitTag, pDisplayUnits->GetModEUnit());
   (*pTable)(0,col++) << COLHDR(_T("(") << Sub2(_T("E"),_T("fg")) << _T(" - ") << Sub2(_T("E"),_T("bg")) << _T(")(Area)"), ForceUnitTag, pDisplayUnits->GetGeneralForceUnit() );
   (*pTable)(0,col++) << COLHDR(_T("(") << Sub2(_T("E"),_T("fg")) << _T(" - ") << Sub2(_T("E"),_T("bg")) << _T(")(Area)(") << Sub2(_T("Y"),_T("cg")) << _T(")"), MomentUnitTag, pDisplayUnits->GetSmallMomentUnit() );

   force.ShowUnitTag(false);
   moment.ShowUnitTag(false);

   RowIndexType row = pTable->GetNumberOfHeaderRows();
   Float64 EA  = 0;
   Float64 EAY = 0;
   IndexType nSlices = pCSD->CrackedSectionSolution->GetSliceCount();
   for ( IndexType sliceIdx = 0; sliceIdx < nSlices; sliceIdx++ )
   {
      const auto& slice = pCSD->CrackedSectionSolution->GetSlice(sliceIdx);
      Float64 slice_area = slice.GetArea();
      Float64 cgY = slice.GetCentroid().Y();
      Float64 Efg = slice.GetForegroundE();
      Float64 Ebg = slice.GetBackgroundE();

      Float64 E = Efg - Ebg;

      Float64 ea = E*slice_area;
      Float64 eay = ea*cgY;

      col = 0;
      (*pTable)(row,col++) << row;
      (*pTable)(row,col++) << area.SetValue(slice_area);
      (*pTable)(row,col++) << cg.SetValue(cgY);
      (*pTable)(row,col++) << stress.SetValue(Efg);
      (*pTable)(row,col++) << stress.SetValue(Ebg);
      (*pTable)(row,col++) << force.SetValue(ea);
      (*pTable)(row,col++) << moment.SetValue(eay);

      EA  += ea;
      EAY += eay;

      row++;
   }

   force.ShowUnitTag(true);
   moment.ShowUnitTag(true);

   (*pPara) << symbol(SUM) << _T("EA  = ") << force.SetValue(EA)   << rptNewLine;
   (*pPara) << symbol(SUM) << _T("EAY = ") << moment.SetValue(EAY)   << rptNewLine;
   (*pPara) << _T("Y = ") << symbol(SUM) << _T("EAY") << _T("/") << symbol(SUM) << _T("EA  = ") << dist.SetValue( EAY/EA ) << rptNewLine;
   (*pPara) << rptNewLine;
   (*pPara) << _T("The cracked section modulus ") << Sub2(_T("I"),_T("cr")) << _T(" is used for the permit rating analysis to evaluate yielding of flexural reinforcement at the Service I limit state. See MBE 6A.5.4.2.2b for guidance.") << rptNewLine;

   return pChapter;
}

Image* CCrackedSectionChapterBuilder::CreateImage(const WBFL::RCSection::CrackedSectionSolution& solution,bool bPositiveMoment) const
{
   CImage image;
   DrawSection(image,solution,bPositiveMoment);

   // get a temporary file name for the image
   TCHAR temp_path[ _MAX_PATH ];
   TCHAR temp_file[ _MAX_PATH ];
   bool should_delete = true;

   if ( ::GetTempPath( _MAX_PATH, temp_path ) == 0 )
      _tcscpy_s(temp_path,_MAX_PATH,_T("\\")); // Couldn't establish a temp path, just use the root drive.

   //
   // Make sure the temp path actually exists
   // We do this by looking for any file in the directory.  If nothing shows up, then the
   // path doesn't exist. (Well, this isn't exactly true, but its the best I can come up
   // with).
   CFileFind finder;
   BOOL bExist;
   CString path(temp_path);
   if ( path[path.GetLength()-1] != '\\' )
   {
      path += _T("\\");
   }

   path += _T("*.*");
   bExist = finder.FindFile(path);
   if ( !bExist )
   {
      _tcscpy_s( temp_path,_MAX_PATH, _T("\\") );
   }

   // This creates a file called _T("temp_file").TMP
   if ( ::GetTempFileName( temp_path, _T("bsexp_"), 0, temp_file ) == 0 )
   {
      // We could not get a temp name, so just use this default
      // (Use a tmp extension so it is in the same format as the one
      //  the OS would have created for us)
      _tcscpy_s( temp_file, _MAX_PATH, _T("bsexp.tmp") );
      should_delete = false;
   }

   // Replace the TMP extension with png
   std::_tstring strFilename;
   strFilename.assign( temp_file );
   strFilename.replace( strFilename.end() - 3, strFilename.end(), _T("png") );

   // We don't want the file Windows created for us
   if ( should_delete )
      ::DeleteFile( temp_file );

   std::transform(std::begin(strFilename), std::end(strFilename), std::begin(strFilename), [](auto& c) {return toupper(c); });

   // this is a const function so we have to cast away const-ness to save
   // the file name
   CCrackedSectionChapterBuilder* pMe = const_cast<CCrackedSectionChapterBuilder*>(this);
   pMe->m_TemporaryImageFiles.push_back(strFilename);

   image.Save(strFilename.c_str(),Gdiplus::ImageFormatPNG);

   Image* pImage = new Image(strFilename.c_str(),Image::Baseline);
   return pImage;

}

void CCrackedSectionChapterBuilder::DrawSection(CImage& image,const WBFL::RCSection::CrackedSectionSolution& solution,bool bPositiveMoment) const
{
   IndexType nSlices = solution.GetSliceCount();

   // determine the bounding box
   WBFL::Geometry::Rect2d bbox;
   for ( IndexType sliceIdx = 0; sliceIdx < nSlices; sliceIdx++ )
   {
      auto box = solution.GetSlice(sliceIdx).GetShape().GetBoundingBox();
      if ( sliceIdx == 0 )
         bbox = box;
      else
         bbox.Union(box);
   }

   // select image size
   Float64 wx = bbox.Width();
   Float64 wy = bbox.Height();
   Float64 aspect_ratio = wx/wy;

   int base_dimension = 400;
   Float64 width_scale = 1.5;
   if ( aspect_ratio < 1 )
   {
      // section is taller than it is wide
      image.Create(int(width_scale*aspect_ratio*base_dimension)+15,base_dimension+15,32);
   }
   else
   {
      // section is wider than it is tall
      image.Create(int(width_scale*base_dimension)+15,int(base_dimension/aspect_ratio)+15,32);
   }


   // set up coordinate mapping
   Float64 mirror_factor = (bPositiveMoment ? 1 : -1); // if neg moment, mirror x and y (so the result is right side up)
   WBFL::Graphing::PointMapper mapper;
   mapper.SetMappingMode(WBFL::Graphing::PointMapper::MapMode::Isotropic);
   mapper.SetWorldExt(mirror_factor*width_scale*wx,mirror_factor*wy);

   Float64 orgY = (bPositiveMoment ? bbox.Top() : bbox.Bottom());
   mapper.SetWorldOrg(0,orgY);

   mapper.SetDeviceExt(image.GetWidth(),image.GetHeight());
   mapper.SetDeviceOrg(int(image.GetWidth()/(width_scale*2))+2,2);

   // Fill image background (otherwise it will be black)
   CDC* pDC = CDC::FromHandle(image.GetDC());
   CRect rect(CPoint(0,0),CSize(image.GetWidth(),image.GetHeight()));
   CBrush bgBrush(BACKGROUND_COLOR);
   CPen bgPen(PS_SOLID,1,BACKGROUND_COLOR);
   CBrush* pOldBrush = pDC->SelectObject(&bgBrush);
   CPen* pOldPen = pDC->SelectObject(&bgPen);
   pDC->Rectangle(rect);
   pDC->SelectObject(pOldBrush);
   pDC->SelectObject(pOldPen);

   // draw each slice
   CPen girderPen(PS_SOLID,1,WHITESMOKE);
   CBrush girderBrush(SEGMENT_FILL_COLOR);
   CBrush voidBrush(VOID_COLOR);
   CBrush tensionBrush(TENSION_COLOR);
   CBrush compressionBrush(COMPRESSION_COLOR);

   pOldPen = pDC->SelectObject(&girderPen);

   std::vector<IndexType> voidIndices;        // contains slice index for void slices
   std::vector<IndexType> neutralIndices;     // contains slice index for neutral slices
   std::vector<IndexType> tensionIndices;     // contains slice index for tension slices
   std::vector<IndexType> compressionIndices; // contains slice index for compression slices

   for ( IndexType sliceIdx = 0; sliceIdx < nSlices; sliceIdx++ )
   {
      const auto& slice = solution.GetSlice(sliceIdx);
      Float64 Efg = slice.GetForegroundE();
      Float64 Ebg = slice.GetBackgroundE();

      if ( IsZero(Efg) && !IsZero(Ebg) )
      {
         // this is a void
         // save the slice index and go to the next slice
         voidIndices.push_back(sliceIdx);
         continue;
      }

      if ( !IsZero(Efg) )
      {
         compressionIndices.push_back(sliceIdx);
      }
      else
      {
         neutralIndices.push_back(sliceIdx);
      }
   }

   std::vector<IndexType>::iterator iter;
   // draw neutral slices first
   pOldBrush = pDC->SelectObject(&girderBrush);
   for ( iter = neutralIndices.begin(); iter != neutralIndices.end(); iter++ )
   {
      IndexType sliceIdx = *iter;
      DrawSlice(solution.GetSlice(sliceIdx).GetShape(),pDC,mapper);
   }

   // draw compression slices
   pDC->SelectObject(&compressionBrush);
   for ( iter = compressionIndices.begin(); iter != compressionIndices.end(); iter++ )
   {
      IndexType sliceIdx = *iter;
      DrawSlice(solution.GetSlice(sliceIdx).GetShape(),pDC,mapper);
   }

   // draw the voids on top of the foreground shape
   pDC->SelectObject(&voidBrush);
   for ( iter = voidIndices.begin(); iter != voidIndices.end(); iter++ )
   {
      IndexType sliceIdx = *iter;
      DrawSlice(solution.GetSlice(sliceIdx).GetShape(),pDC,mapper);
   }

   pDC->SelectObject(pOldBrush);
   pDC->SelectObject(pOldPen);

   image.ReleaseDC();
}

void CCrackedSectionChapterBuilder::DrawSlice(const WBFL::Geometry::Shape& shape,CDC* pDC, WBFL::Graphing::PointMapper& mapper) const
{
   auto points = shape.GetPolyPoints();
   if (points.size() < 3)
   {
       // the shape is an area without an outline (reinforcement). Mark its location with a small box
       if (points.empty()) return;

       LONG dx, dy;
       mapper.WPtoDP(points.front().X(), points.front().Y(), &dx, &dy);

       CRect box(CPoint(dx, dy), CSize(0, 0));
       box.top -= 2;
       box.bottom += 2;
       box.left -= 2;
       box.right += 2;

       pDC->Rectangle(box);
   }
   else
   {
       std::vector<CPoint> device_points;
       device_points.reserve(points.size());
       for (const auto& point : points)
       {
           LONG dx, dy;
           mapper.WPtoDP(point.X(), point.Y(), &dx, &dy);
           device_points.emplace_back(dx, dy);
       }

       pDC->Polygon(device_points.data(), (int)device_points.size());
   }
}