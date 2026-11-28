// the_connector_chatDoc.cpp : implementation of the CTheConnectorChatDoc class
//

#include "stdafx.h"
#include "the_connector_chat.h"

#include "the_connector_chatDoc.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatDoc

IMPLEMENT_DYNCREATE(CTheConnectorChatDoc, CDocument)

BEGIN_MESSAGE_MAP(CTheConnectorChatDoc, CDocument)
	//{{AFX_MSG_MAP(CTheConnectorChatDoc)
		// NOTE - the ClassWizard will add and remove mapping macros here.
		//    DO NOT EDIT what you see in these blocks of generated code!
	//}}AFX_MSG_MAP
	ON_COMMAND(ID_FILE_SEND_MAIL, OnFileSendMail)
	ON_UPDATE_COMMAND_UI(ID_FILE_SEND_MAIL, OnUpdateFileSendMail)
END_MESSAGE_MAP()

BEGIN_DISPATCH_MAP(CTheConnectorChatDoc, CDocument)
	//{{AFX_DISPATCH_MAP(CTheConnectorChatDoc)
		// NOTE - the ClassWizard will add and remove mapping macros here.
		//      DO NOT EDIT what you see in these blocks of generated code!
	//}}AFX_DISPATCH_MAP
END_DISPATCH_MAP()

// Note: we add support for IID_ITheConnectorChat to support typesafe binding
//  from VBA.  This IID must match the GUID that is attached to the 
//  dispinterface in the .ODL file.

// {0D0ADA47-C5BA-11F1-BC35-080027DC5FD0}
static const IID IID_ITheConnectorChat =
{ 0xd0ada47, 0xc5ba, 0x11f1, { 0xbc, 0x35, 0x8, 0x0, 0x27, 0xdc, 0x5f, 0xd0 } };

BEGIN_INTERFACE_MAP(CTheConnectorChatDoc, CDocument)
	INTERFACE_PART(CTheConnectorChatDoc, IID_ITheConnectorChat, Dispatch)
END_INTERFACE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatDoc construction/destruction

CTheConnectorChatDoc::CTheConnectorChatDoc()
{
	// TODO: add one-time construction code here

	EnableAutomation();

	AfxOleLockApp();
}

CTheConnectorChatDoc::~CTheConnectorChatDoc()
{
	AfxOleUnlockApp();
}

BOOL CTheConnectorChatDoc::OnNewDocument()
{
	if (!CDocument::OnNewDocument())
		return FALSE;

	// TODO: add reinitialization code here
	// (SDI documents will reuse this document)

	return TRUE;
}



/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatDoc serialization

void CTheConnectorChatDoc::Serialize(CArchive& ar)
{
	if (ar.IsStoring())
	{
		// TODO: add storing code here
	}
	else
	{
		// TODO: add loading code here
	}
}

/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatDoc diagnostics

#ifdef _DEBUG
void CTheConnectorChatDoc::AssertValid() const
{
	CDocument::AssertValid();
}

void CTheConnectorChatDoc::Dump(CDumpContext& dc) const
{
	CDocument::Dump(dc);
}
#endif //_DEBUG

/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatDoc commands
