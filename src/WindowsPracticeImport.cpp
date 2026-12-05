#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include "WindowsPracticeImport.hpp"
#include "CustomPractice.hpp"
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <asyncinfo.h>
#include <filter.h>
#include <filterr.h>
#include <msopc.h>
#include <ntquery.h>
#include <roapi.h>
#include <shcore.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <windows.storage.streams.h>
#include <winstring.h>
#include <xmllite.h>
#include "WindowsPracticeWinRT.hpp"

#include <algorithm>
#include <chrono>
#include <cwctype>
#include <limits>
#include <string_view>
#include <thread>

namespace {
using namespace PracticeWinRT;
using Status = PracticeImportStatus;

void Check(HRESULT result) {
    if (FAILED(result)) throw result;
}

template <typename Interface>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { if (ptr_) ptr_->Release(); }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    Interface* Get() const { return ptr_; }
    Interface* operator->() const { return ptr_; }
    Interface** Out() { return &ptr_; }
    void** RawOut() { return reinterpret_cast<void**>(&ptr_); }

private:
    Interface* ptr_ = nullptr;
};

class RuntimeApartment {
public:
    RuntimeApartment() { Check(RoInitialize(RO_INIT_MULTITHREADED)); }
    ~RuntimeApartment() { RoUninitialize(); }
};

class RuntimeString {
public:
    RuntimeString() = default;
    explicit RuntimeString(std::wstring_view text) {
        Check(WindowsCreateString(text.data(), static_cast<UINT32>(text.size()), &value_));
    }
    ~RuntimeString() { WindowsDeleteString(value_); }
    RuntimeString(const RuntimeString&) = delete;
    RuntimeString& operator=(const RuntimeString&) = delete;

    HSTRING Get() const { return value_; }
    HSTRING* Out() { return &value_; }
    std::wstring_view View() const {
        UINT32 length = 0;
        const auto* text = WindowsGetStringRawBuffer(value_, &length);
        return {text, length};
    }

private:
    HSTRING value_ = nullptr;
};

void GetFactory(std::wstring_view className, REFIID iid, void** factory) {
    Check(RoGetActivationFactory(RuntimeString(className).Get(), iid, factory));
}

void WaitFor(IInspectable* operation) {
    ComPtr<IAsyncInfo> info;
    Check(operation->QueryInterface(__uuidof(IAsyncInfo), info.RawOut()));
    AsyncStatus status = Started;
    do {
        Check(info->get_Status(&status));
        if (status == Started) std::this_thread::sleep_for(std::chrono::milliseconds(12));
    } while (status == Started);
    if (status != Completed) {
        HRESULT error = E_ABORT;
        Check(info->get_ErrorCode(&error));
        throw FAILED(error) ? error : E_ABORT;
    }
}

void AppendLine(std::wstring& text, std::wstring_view line) {
    if (!text.empty()) text.push_back(L'\n');
    text.append(line);
}

std::wstring ExtractDocx(const std::filesystem::path& path) {
    ComPtr<IOpcFactory> factory;
    Check(CoCreateInstance(__uuidof(OpcFactory), nullptr, CLSCTX_INPROC_SERVER,
                           __uuidof(IOpcFactory), factory.RawOut()));
    ComPtr<IStream> zip;
    Check(factory->CreateStreamOnFile(path.c_str(), OPC_STREAM_IO_READ, nullptr, FILE_ATTRIBUTE_NORMAL, zip.Out()));
    ComPtr<IOpcPackage> package;
    Check(factory->ReadPackageFromStream(zip.Get(), OPC_READ_DEFAULT, package.Out()));
    ComPtr<IOpcRelationshipSet> relationships;
    Check(package->GetRelationshipSet(relationships.Out()));

    ComPtr<IOpcPartUri> partUri;
    for (const auto* type : {
            L"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument",
            L"http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument"}) {
        ComPtr<IOpcRelationshipEnumerator> connections;
        Check(relationships->GetEnumeratorForType(type, connections.Out()));
        BOOL found = FALSE;
        Check(connections->MoveNext(&found));
        if (!found) continue;
        ComPtr<IOpcRelationship> connection;
        Check(connections->GetCurrent(connection.Out()));
        OPC_URI_TARGET_MODE targetMode{};
        Check(connection->GetTargetMode(&targetMode));
        if (targetMode != OPC_URI_TARGET_MODE_INTERNAL) throw E_FAIL;
        ComPtr<IUri> target;
        ComPtr<IOpcUri> root;
        Check(connection->GetTargetUri(target.Out()));
        Check(factory->CreatePackageRootUri(root.Out()));
        Check(root->CombinePartUri(target.Get(), partUri.Out()));
        break;
    }
    if (!partUri.Get()) throw E_FAIL;

    ComPtr<IOpcPartSet> parts;
    ComPtr<IOpcPart> part;
    ComPtr<IStream> xml;
    Check(package->GetPartSet(parts.Out()));
    Check(parts->GetPart(partUri.Get(), part.Out()));
    Check(part->GetContentStream(xml.Out()));

    ComPtr<IXmlReader> reader;
    Check(CreateXmlReader(__uuidof(IXmlReader), reader.RawOut(), nullptr));
    Check(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit));
    Check(reader->SetInput(xml.Get()));
    std::wstring text;
    XmlNodeType node{};
    bool inBody = false;
    bool inText = false;
    bool sawParagraph = false;
    HRESULT result;
    while ((result = reader->Read(&node)) == S_OK) {
        if (inText && (node == XmlNodeType_Text || node == XmlNodeType_Whitespace || node == XmlNodeType_CDATA)) {
            const wchar_t* value = nullptr;
            UINT length = 0;
            Check(reader->GetValue(&value, &length));
            text.append(value, length);
        } else if (node == XmlNodeType_Element || node == XmlNodeType_EndElement) {
            const wchar_t* uri = nullptr;
            const wchar_t* localName = nullptr;
            Check(reader->GetNamespaceUri(&uri, nullptr));
            const std::wstring_view ns(uri);
            if (ns != L"http://schemas.openxmlformats.org/wordprocessingml/2006/main" &&
                ns != L"http://purl.oclc.org/ooxml/wordprocessingml/main") continue;
            Check(reader->GetLocalName(&localName, nullptr));
            const std::wstring_view name(localName);
            const bool opening = node == XmlNodeType_Element;
            if (name == L"body") inBody = opening && !reader->IsEmptyElement();
            if (!inBody) continue;
            if (name == L"t") inText = opening && !reader->IsEmptyElement();
            if (!opening) continue;
            if (name == L"p") {
                if (sawParagraph) text.push_back(L'\n');
                sawParagraph = true;
            } else if (name == L"br" || name == L"cr") {
                text.push_back(L'\n');
            } else if (name == L"tab") {
                text.push_back(L' ');
            }
        }
    }
    Check(result);
    return text;
}

std::wstring ExtractLegacyWord(const std::filesystem::path& path) {
    ComPtr<IFilter> filter;
    Check(LoadIFilter(path.c_str(), nullptr, filter.RawOut()));
    ULONG flags = 0;
    Check(filter->Init(IFILTER_INIT_CANON_PARAGRAPHS | IFILTER_INIT_APPLY_INDEX_ATTRIBUTES |
                       IFILTER_INIT_DISABLE_EMBEDDED, 0, nullptr, &flags));
    std::wstring text;
    STAT_CHUNK chunk{};
    HRESULT result;
    while ((result = filter->GetChunk(&chunk)) == S_OK) {
        if (!(chunk.flags & CHUNK_TEXT)) continue;
        if (!text.empty() && chunk.breakType != CHUNK_NO_BREAK) {
            text.push_back(chunk.breakType >= CHUNK_EOP ? L'\n' : L' ');
        }
        wchar_t buffer[4096];
        for (;;) {
            ULONG length = static_cast<ULONG>(std::size(buffer));
            const auto read = filter->GetText(&length, buffer);
            if (read == FILTER_E_NO_MORE_TEXT || read == FILTER_E_NO_TEXT) break;
            Check(read);
            text.append(buffer, length);
            if (read == FILTER_S_LAST_TEXT || !length) break;
        }
    }
    if (result != FILTER_E_END_OF_CHUNKS) Check(result);
    while (!text.empty() && (text.back() == L'\r' || text.back() == L'\n')) text.pop_back();
    return text;
}

class ImageRecognizer {
public:
    explicit ImageRecognizer(PracticeLanguage language) : language_(language) {
        ComPtr<LanguageFactory> languages;
        GetFactory(L"Windows.Globalization.Language", kLanguageFactory, languages.RawOut());
        ComPtr<IInspectable> selected;
        const RuntimeString tag(language == PracticeLanguage::Chinese ? L"zh-Hans-CN" : L"en-US");
        Check(languages->CreateLanguage(tag.Get(), selected.Out()));
        ComPtr<OcrEngineStatics> ocr;
        GetFactory(L"Windows.Media.Ocr.OcrEngine", kOcrEngineStatics, ocr.RawOut());
        Check(ocr->TryCreateFromLanguage(selected.Get(), engine_.Out()));
        if (!engine_.Get()) throw Status::MissingOcrLanguage;
        Check(ocr->GetMaxImageDimension(&maxSize_));

        Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                               __uuidof(IWICImagingFactory), imaging_.RawOut()));
        Check(CoCreateInstance(kSoftwareBitmapNativeFactoryClass, nullptr, CLSCTX_INPROC_SERVER,
                               kSoftwareBitmapNativeFactory, nativeBitmap_.RawOut()));
    }

    unsigned MaxSize() const { return maxSize_; }

    std::wstring Read(IStream* stream) const {
        ComPtr<IWICBitmapDecoder> decoder;
        Check(imaging_->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, decoder.Out()));
        ComPtr<IWICBitmapFrameDecode> frame;
        Check(decoder->GetFrame(0, frame.Out()));
        auto* source = static_cast<IWICBitmapSource*>(frame.Get());
        ComPtr<IWICBitmapFlipRotator> rotator;
        const auto rotation = ExifRotation(frame.Get());
        if (rotation != WICBitmapTransformRotate0) {
            Check(imaging_->CreateBitmapFlipRotator(rotator.Out()));
            Check(rotator->Initialize(source, rotation));
            source = rotator.Get();
        }

        UINT width = 0, height = 0;
        Check(source->GetSize(&width, &height));
        const auto longest = std::max(width, height);
        ComPtr<IWICBitmapScaler> scaler;
        if (longest > maxSize_) {
            const double scale = static_cast<double>(maxSize_) / longest;
            const auto newWidth = std::max(1u, static_cast<UINT>(width * scale));
            const auto newHeight = std::max(1u, static_cast<UINT>(height * scale));
            Check(imaging_->CreateBitmapScaler(scaler.Out()));
            Check(scaler->Initialize(source, newWidth, newHeight, WICBitmapInterpolationModeFant));
            source = scaler.Get();
        }
        ComPtr<IWICBitmapSource> converted;
        Check(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, source, converted.Out()));
        ComPtr<IWICBitmap> bitmap;
        Check(imaging_->CreateBitmapFromSource(converted.Get(), WICBitmapCacheOnLoad, bitmap.Out()));
        ComPtr<IInspectable> softwareBitmap;
        Check(nativeBitmap_->CreateFromWICBitmap(bitmap.Get(), TRUE, kSoftwareBitmap, softwareBitmap.RawOut()));

        ComPtr<AsyncOperation<OcrResult>> operation;
        Check(engine_->RecognizeAsync(softwareBitmap.Get(), operation.Out()));
        WaitFor(operation.Get());
        ComPtr<OcrResult> result;
        Check(operation->GetResults(result.Out()));
        ComPtr<OcrLines> lines;
        Check(result->GetLines(lines.Out()));
        UINT32 size = 0;
        Check(lines->GetSize(&size));
        std::wstring text;
        for (UINT32 index = 0; index < size; ++index) {
            ComPtr<OcrLine> line;
            Check(lines->GetAt(index, line.Out()));
            AppendLine(text, ReadLine(line.Get()));
        }
        return text;
    }

private:
    std::wstring ReadLine(OcrLine* line) const {
        RuntimeString value;
        Check(line->GetText(value.Out()));
        if (language_ == PracticeLanguage::English) return std::wstring(value.View());

        // Windows OCR inserts spaces between Chinese words. Use their image bounds
        // to retain spacing where there is a visible gap in the source.
        ComPtr<OcrWords> words;
        Check(line->GetWords(words.Out()));
        UINT32 size = 0;
        Check(words->GetSize(&size));
        std::wstring text;
        Rect previous{};
        for (UINT32 index = 0; index < size; ++index) {
            ComPtr<OcrWord> word;
            Check(words->GetAt(index, word.Out()));
            RuntimeString content;
            Check(word->GetText(content.Out()));
            const auto characters = content.View();
            if (characters.empty()) continue;
            Rect bounds{};
            Check(word->GetBoundingRect(&bounds));
            if (!text.empty()) {
                const bool chineseBoundary = text.back() >= 0x2000 && characters.front() >= 0x2000;
                const float gap = bounds.X - previous.X - previous.Width;
                if (!chineseBoundary || gap > 0.35f * std::max(bounds.Height, previous.Height)) text += L' ';
            }
            text.append(characters);
            previous = bounds;
        }
        return text.empty() ? std::wstring(value.View()) : text;
    }

    static WICBitmapTransformOptions ExifRotation(IWICBitmapFrameDecode* frame) {
        ComPtr<IWICMetadataQueryReader> metadata;
        if (FAILED(frame->GetMetadataQueryReader(metadata.Out()))) return WICBitmapTransformRotate0;
        PROPVARIANT value{};
        const auto result = metadata->GetMetadataByName(L"/app1/ifd/{ushort=274}", &value);
        const auto orientation = SUCCEEDED(result) && value.vt == VT_UI2 ? value.uiVal : 1;
        PropVariantClear(&value);
        constexpr WICBitmapTransformOptions transforms[]{
            WICBitmapTransformRotate0, WICBitmapTransformRotate0, WICBitmapTransformFlipHorizontal,
            WICBitmapTransformRotate180, WICBitmapTransformFlipVertical,
            static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal),
            WICBitmapTransformRotate90,
            static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal),
            WICBitmapTransformRotate270};
        return orientation >= 1 && orientation <= 8 ? transforms[orientation] : WICBitmapTransformRotate0;
    }

    PracticeLanguage language_;
    UINT32 maxSize_ = 0;
    ComPtr<OcrEngine> engine_;
    ComPtr<IWICImagingFactory> imaging_;
    ComPtr<SoftwareBitmapNativeFactory> nativeBitmap_;
};

std::wstring RecognizePdf(const std::filesystem::path& path, const ImageRecognizer& recognizer) {
    ComPtr<RandomAccessStream> input;
    Check(CreateRandomAccessStreamOnFile(path.c_str(), 0, __uuidof(RandomAccessStream), input.RawOut()));
    ComPtr<PdfDocumentStatics> factory;
    GetFactory(L"Windows.Data.Pdf.PdfDocument", kPdfDocumentStatics, factory.RawOut());
    ComPtr<AsyncOperation<PdfDocument>> loading;
    Check(factory->LoadFromStreamAsync(input.Get(), loading.Out()));
    WaitFor(loading.Get());
    ComPtr<PdfDocument> pdf;
    Check(loading->GetResults(pdf.Out()));
    UINT32 pageCount = 0;
    Check(pdf->GetPageCount(&pageCount));

    ComPtr<IActivationFactory> optionsFactory;
    GetFactory(L"Windows.Data.Pdf.PdfPageRenderOptions", __uuidof(IActivationFactory), optionsFactory.RawOut());
    ComPtr<IActivationFactory> streamFactory;
    GetFactory(L"Windows.Storage.Streams.InMemoryRandomAccessStream", __uuidof(IActivationFactory),
               streamFactory.RawOut());
    std::wstring text;
    const auto maxDimension = static_cast<float>(std::min(2400u, recognizer.MaxSize()));
    for (UINT32 index = 0; index < pageCount; ++index) {
        ComPtr<PdfPage> page;
        Check(pdf->GetPage(index, page.Out()));
        Size size{};
        Check(page->GetSize(&size));
        if (!(size.Width > 0 && size.Height > 0)) throw E_FAIL;
        const float scale = maxDimension / std::max(size.Width, size.Height);

        ComPtr<IInspectable> optionsInstance;
        ComPtr<PdfRenderOptions> options;
        Check(optionsFactory->ActivateInstance(optionsInstance.Out()));
        Check(optionsInstance->QueryInterface(kPdfRenderOptions, options.RawOut()));
        Check(options->PutDestinationWidth(std::max(1u, static_cast<UINT32>(size.Width * scale))));
        Check(options->PutDestinationHeight(std::max(1u, static_cast<UINT32>(size.Height * scale))));

        ComPtr<IInspectable> streamInstance;
        ComPtr<RandomAccessStream> pixels;
        Check(streamFactory->ActivateInstance(streamInstance.Out()));
        Check(streamInstance->QueryInterface(__uuidof(RandomAccessStream), pixels.RawOut()));
        ComPtr<AsyncAction> rendering;
        Check(page->RenderWithOptionsToStreamAsync(pixels.Get(), options.Get(), rendering.Out()));
        WaitFor(rendering.Get());
        Check(rendering->GetResults());
        Check(pixels->Seek(0));
        ComPtr<IStream> wicStream;
        Check(CreateStreamOverRandomAccessStream(pixels.Get(), __uuidof(IStream), wicStream.RawOut()));
        const auto pageText = recognizer.Read(wicStream.Get());
        if (!pageText.empty()) AppendLine(text, pageText);
    }
    return text;
}

void DecodeWindowsText(std::wstring_view source, std::u32string& text) {
    if (source.empty()) return;
    if (source.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw E_FAIL;
    const auto size = static_cast<int>(source.size());
    const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, source.data(), size, nullptr, 0, nullptr, nullptr);
    if (!count) throw E_FAIL;
    std::string utf8(count, '\0');
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, source.data(), size, utf8.data(), count, nullptr, nullptr) ||
        DecodePracticeText(utf8, text) != TextLoadResult::Loaded) throw E_FAIL;
}

}  // namespace

PracticeImport ImportPracticeFile(const std::filesystem::path& path, PracticeLanguage language) {
    std::wstring extension = path.extension().wstring();
    for (auto& letter : extension) letter = static_cast<wchar_t>(std::towlower(letter));
    const bool image = extension == L".jpg" || extension == L".jpeg" || extension == L".png" ||
                       extension == L".bmp" || extension == L".tif" || extension == L".tiff" ||
                       extension == L".heic";
    const bool pdf = extension == L".pdf";
    const bool recognized = image || pdf;
    try {
        std::u32string text;
        if (extension == L".txt") {
            const auto result = ReadPracticeText(path, text);
            if (result == TextLoadResult::InvalidUtf8) return {Status::InvalidUtf8, {}};
            if (result == TextLoadResult::ReadFailed) return {Status::ReadFailed, {}};
        } else if (extension == L".docx" || extension == L".doc" || recognized) {
            const RuntimeApartment runtime;
            if (extension == L".docx") {
                DecodeWindowsText(ExtractDocx(path), text);
            } else if (extension == L".doc") {
                DecodeWindowsText(ExtractLegacyWord(path), text);
            } else {
                const ImageRecognizer recognizer(language);
                if (pdf) {
                    DecodeWindowsText(RecognizePdf(path, recognizer), text);
                } else {
                    ComPtr<IStream> photo;
                    Check(SHCreateStreamOnFileEx(path.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
                                                 FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, photo.Out()));
                    DecodeWindowsText(recognizer.Read(photo.Get()), text);
                }
            }
        } else {
            return {Status::Unsupported, {}};
        }
        if (std::all_of(text.begin(), text.end(), IsPracticeWhitespace)) return {Status::Empty, {}, recognized};
        return {Status::Loaded, std::move(text), recognized};
    } catch (const Status& status) {
        return {status, {}, recognized};
    } catch (const HRESULT&) {
        return {Status::ReadFailed, {}, recognized};
    }
}
