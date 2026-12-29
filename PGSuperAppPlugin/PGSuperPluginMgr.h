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
#ifndef INCLUDED_PGSUPERIEPLUGINMGR_H_
#define INCLUDED_PGSUPERIEPLUGINMGR_H_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "Plugins\PGSuperIEPlugin.h"
#include <boost/dll/import.hpp>

class CPGSuperPluginMgrBase
{
public:
   CPGSuperPluginMgrBase();

   bool LoadPlugins();
   void UnloadPlugins();
   IndexType GetImporterCount();
   IndexType GetExporterCount();

   /// Runs the importer or exporter with a menu command, for the user. Does nothing if no plug-in has the command. Throws if it fails.
   void Import(UINT commandID, std::shared_ptr<WBFL::EAF::Broker> pBroker) const;
   void Export(UINT commandID, std::shared_ptr<WBFL::EAF::Broker> pBroker) const;

   std::shared_ptr<PGS::IDataImporter> GetImporter(IndexType key, bool bByIndex) const;
   std::shared_ptr<PGS::IDataExporter> GetExporter(IndexType key, bool bByIndex) const;
   UINT GetImporterCommand(IndexType idx);
   UINT GetExporterCommand(IndexType idx);
   const CBitmap* GetImporterBitmap(IndexType idx);
   const CBitmap* GetExporterBitmap(IndexType idx);
   void LoadDocumentationMaps();
   std::pair<WBFL::EAF::HelpResult,CString> GetDocumentLocation(LPCTSTR lpszDocSetName,UINT nHID);

protected:
   virtual CATID GetImporterCATID() = 0;
   virtual CATID GetExporterCATID() = 0;

private:
   template <class T>
   struct Record
   {
      UINT commandID; CBitmap Bitmap; std::shared_ptr<T> Plugin; std::_tstring Name;
      Record() {}
      Record(const Record& other)
      {
         Bitmap.Detach();

         CBitmap* pBmp = const_cast<CBitmap*>(&(other.Bitmap));
         Bitmap.Attach(pBmp->Detach());

         commandID = other.commandID;
         Plugin = other.Plugin;
         Name = other.Name;
      }
      Record& operator=(const Record& other)
      {
         Bitmap.Detach();

         CBitmap* pBmp = const_cast<CBitmap*>(&(other.Bitmap));
         Bitmap.Attach(pBmp->Detach());

         commandID = other.commandID;
         Plugin = other.Plugin;
         Name = other.Name;
         return *this;
      }
   };

   typedef Record<PGS::IDataImporter> ImporterRecord;
   typedef Record<PGS::IDataExporter> ExporterRecord;

   std::vector<ImporterRecord> m_ImporterPlugins;
   std::vector<ExporterRecord> m_ExporterPlugins;
};

class CPGSuperPluginMgr : public CPGSuperPluginMgrBase
{
protected:
   virtual CATID GetImporterCATID() override {return CATID_PGSuperDataImporter;}
   virtual CATID GetExporterCATID() override {return CATID_PGSuperDataExporter;}
};

class CPGSplicePluginMgr : public CPGSuperPluginMgrBase
{
protected:
   virtual CATID GetImporterCATID() override {return CATID_PGSpliceDataImporter;}
   virtual CATID GetExporterCATID() override {return CATID_PGSpliceDataExporter;}
};

#endif // !defined(INCLUDED_PGSUPERIEPLUGINMGR_H_)
