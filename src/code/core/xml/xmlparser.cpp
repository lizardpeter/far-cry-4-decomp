#include "code/core/xml/xmlparser.h"
#include "code/core/file/file.h"
#include "code/core/file/filemanager.h"
#include "code/core/xml/expat/expat.h"
#include "code/core/xml/readonlyxml.h"

static const int READ_SIZE = 0x10000;  // our name

// 1800792C0  code/core/xml/xmlparser.cpp:30
void XmlParserImp::startElement(void* userData, const char* name, const char** atts) {
    ((XmlParserImp*)userData)->onStartElement(name, atts);
}

// 180071960  code/core/xml/xmlparser.cpp:33
void XmlParserImp::endElement(void* userData, const char* name) { ((XmlParserImp*)userData)->onEndElement(name); }

// 180071970  code/core/xml/xmlparser.cpp:36
void XmlParserImp::characterData(void* userData, const char* s, int length) {
    ((XmlParserImp*)userData)->onRawData(s, length);
}

// 180077F60  code/core/xml/xmlparser.cpp:58
void XmlParserImp::onStartElement(const char* name, const char** atts) {
    XmlNodeRef parent;
    XmlNodeRef node(CreateXmlNode(name));
    if (m_nodeStack.Size() == 0)
        m_root = node;
    else
        parent = m_nodeStack.End()[-1];
    new (m_nodeStack.Append(1)) XmlNodeRef(node);
    m_nodeContentStack.InlinePushBack(ndString());
    if (parent)
        parent->addChild(node);
    int count = 0;
    while (atts[count])
        count += 2;
    node->ReserveAttr(count / 2);
    for (int i = 0; atts[i]; i += 2)
        node->setAttrText(atts[i], atts[i + 1]);
}

// 18006F330  code/core/xml/xmlparser.cpp:95
void XmlParserImp::onEndElement(const char*) {
    if (m_nodeStack.Size() == 0)
        return;
    m_nodeStack.End()[-1]->transferContent(m_nodeContentStack.End()[-1]);
    m_nodeStack.PopBack();
    m_nodeContentStack.PopBack();
}

// Inlined in characterData. Pieces of nothing but white space are left out, wherever Expat cut the text.
void XmlParserImp::onRawData(const char* data, int length) {
    bool hasText = false;
    for (int i = 0; i < length; i++) {
        if (data[i] < '\t' || (data[i] > '\n' && data[i] != ' '))
            hasText = true;
    }
    if (hasText && m_nodeStack.Size() && data)
        m_nodeContentStack.End()[-1].Append(data, length);
}

// 18007C230  code/core/xml/xmlparser.cpp:134  After an error, what was read before it.
XmlNodeRef XmlParserImp::parse(const char* buffer, int length, ndString& errorString, bool isFinal) {
    if (!m_parser) {
        m_parser = XML_ParserCreate_MM(nullptr, nullptr, nullptr);
        XML_SetUserData(m_parser, this);
        XML_SetElementHandler(m_parser, startElement, endElement);
        XML_SetCharacterDataHandler(m_parser, characterData);
    }
    if (!XML_Parse(m_parser, buffer, length, isFinal)) {
        char* message = (char*)CMemMng::NMalloc(0x8000, 0);
        int line = XML_GetCurrentLineNumber(m_parser);
        sprintf(message, "XML Error: %s at line %d", XML_ErrorString(XML_GetErrorCode(m_parser)), line);
        errorString = message;
        CMemMng::NFree(message);
        isFinal = true;
    }
    if (!isFinal)
        return nullptr;
    XmlNodeRef root = m_root;
    XML_ParserFree(m_parser);
    m_parser = nullptr;
    m_root = nullptr;
    return root;
}

// 180035410
XmlParser::~XmlParser() {}

// 180069A80  code/core/xml/xmlparser.cpp:173
XmlNodeRef XmlParser::parse(const char* fileName, const char* name) {
    m_errorString.m_container.Release();
    XmlParserImp unused;
    IFile* file = CFileManager::GetInstance()->FileOpen(fileName, IFileSystem::EOpenAccess_Read, false);
    if (!file)
        return nullptr;
    XmlNodeRef root = parse(file, name, false);
    CFileManager::GetInstance()->FileClose(file);
    return root;
}

// 1800719D0  code/core/xml/xmlparser.cpp:197
XmlNodeRef XmlParser::convertToReadOnly(XmlConstNodeRef node) { return CReadOnlyXmlNode::CreateReadOnlyXmlNode(node); }

// 18007C3E0  code/core/xml/xmlparser.cpp:203  From where the file is to its end. A zero byte is a binary document.
XmlNodeRef XmlParser::parse(IFile* file, const char*, bool) {
    m_errorString.m_container.Release();
    XmlParserImp parser;
    XmlNodeRef root;
    if (!file)
        return root;
    int position = (int)file->Seek(0, IFileSystem::ESeekMoveMode_Cur);
    int size = (int)file->GetSize() - position;
    if (!size)
        return root;
    char* buffer = (char*)CMemMng::NMalloc(READ_SIZE, 0);
    int read = file->Read(buffer, READ_SIZE);
    if (*buffer == 0) {
        if (size > READ_SIZE) {
            char* whole = (char*)CMemMng::NMalloc(size, 0);
            memcpy(whole, buffer, READ_SIZE);
            file->Read(whole + READ_SIZE, size - READ_SIZE);
            CMemMng::NFree(buffer);
            buffer = whole;
        }
        root = loadReadOnlyBuffer(buffer, size);
        if (!root)
            m_errorString = "loadReadOnlyBuffer failed.";
    } else {
        int more = size / READ_SIZE;
        root = parser.parse(buffer, read, m_errorString, more == 0);
        for (int i = 1; i <= more; i++) {
            read = file->Read(buffer, READ_SIZE);
            root = parser.parse(buffer, read, m_errorString, i == more);
        }
    }
    CMemMng::NFree(buffer);
    return root;
}

// 18005B230  code/core/xml/xmlparser.cpp:266
XmlNodeRef XmlParser::parseBuffer(const char* buffer) { return parseBuffer(buffer, (int)strlen(buffer)); }

// 18007C6B0  code/core/xml/xmlparser.cpp:272
XmlNodeRef XmlParser::parseBuffer(const char* buffer, int length) {
    XmlNodeRef root;
    if (*buffer == 0) {
        root = loadReadOnlyBuffer(buffer, length);
    } else {
        m_errorString = "";
        XmlParserImp parser;
        root = parser.parse(buffer, length, m_errorString, true);
    }
    return root;
}

// 18006CB60  code/core/xml/xmlparser.cpp:294
XmlNodeRef XmlParser::loadReadOnlyBuffer(const char* buffer, int length) {
    return CReadOnlyXmlNode::LoadNodesFromBuffer((const signed char*)buffer, length);
}
