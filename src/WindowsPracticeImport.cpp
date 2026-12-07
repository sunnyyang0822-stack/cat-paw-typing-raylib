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
#include <cmath>
#include <cwctype>
#include <limits>
#include <string_view>
#include <thread>
#include <vector>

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
    ImageRecognizer() {
        ComPtr<LanguageFactory> languages;
        GetFactory(L"Windows.Globalization.Language", kLanguageFactory, languages.RawOut());
        ComPtr<OcrEngineStatics> ocr;
        GetFactory(L"Windows.Media.Ocr.OcrEngine", kOcrEngineStatics, ocr.RawOut());
        const auto createEngine = [&](const wchar_t* tag, ComPtr<OcrEngine>& engine) {
            ComPtr<IInspectable> selected;
            const RuntimeString name(tag);
            Check(languages->CreateLanguage(name.Get(), selected.Out()));
            Check(ocr->TryCreateFromLanguage(selected.Get(), engine.Out()));
        };
        createEngine(L"zh-Hans-CN", chinese_);
        createEngine(L"en-US", english_);
        if (!chinese_.Get() && !english_.Get()) throw Status::MissingOcrLanguage;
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
            width = newWidth;
            height = newHeight;
        }
        ComPtr<IInspectable> softwareBitmap;
        MakeBitmap(source, softwareBitmap);

        auto chinese = Recognize(chinese_.Get(), softwareBitmap.Get());
        const auto english = Recognize(english_.Get(), softwareBitmap.Get());
        try {
            RetrySplitIdeographs(source, width, height, chinese);
        } catch (const HRESULT&) {
            // The original OCR result is still available if resampling fails.
        }
        std::wstring text;
        if (chinese.empty()) {
            for (const auto& line : english) AppendLine(text, Join(line, true));
        } else {
            for (const auto& line : chinese) AppendLine(text, Join(MergeEnglish(line, english)));
        }
        return text;
    }

private:
    struct Word {
        std::wstring text;
        Rect bounds;
    };
    using Line = std::vector<Word>;

    void MakeBitmap(IWICBitmapSource* source, ComPtr<IInspectable>& softwareBitmap) const {
        ComPtr<IWICBitmapSource> converted;
        Check(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, source, converted.Out()));
        ComPtr<IWICBitmap> bitmap;
        Check(imaging_->CreateBitmapFromSource(converted.Get(), WICBitmapCacheOnLoad, bitmap.Out()));
        Check(nativeBitmap_->CreateFromWICBitmap(bitmap.Get(), TRUE, kSoftwareBitmap, softwareBitmap.RawOut()));
    }

    static std::vector<Line> Recognize(OcrEngine* engine, IInspectable* bitmap) {
        if (!engine) return {};
        ComPtr<AsyncOperation<OcrResult>> operation;
        Check(engine->RecognizeAsync(bitmap, operation.Out()));
        WaitFor(operation.Get());
        ComPtr<OcrResult> result;
        Check(operation->GetResults(result.Out()));
        ComPtr<OcrLines> lines;
        Check(result->GetLines(lines.Out()));
        UINT32 count = 0;
        Check(lines->GetSize(&count));
        std::vector<Line> output;
        for (UINT32 index = 0; index < count; ++index) {
            ComPtr<OcrLine> line;
            Check(lines->GetAt(index, line.Out()));
            ComPtr<OcrWords> words;
            Check(line->GetWords(words.Out()));
            UINT32 size = 0;
            Check(words->GetSize(&size));
            Line entries;
            for (UINT32 wordIndex = 0; wordIndex < size; ++wordIndex) {
                ComPtr<OcrWord> word;
                Check(words->GetAt(wordIndex, word.Out()));
                RuntimeString content;
                Check(word->GetText(content.Out()));
                if (content.View().empty()) continue;
                Rect bounds{};
                Check(word->GetBoundingRect(&bounds));
                if (!entries.empty() && content.View() == L"\u00b7" && IsBaselinePeriod(entries.back(), bounds)) {
                    auto& previous = entries.back();
                    previous.text += L'.';
                    previous.bounds.Width = Right(bounds) - previous.bounds.X;
                } else {
                    entries.push_back({std::wstring(content.View()), bounds});
                }
            }
            if (!entries.empty()) output.push_back(std::move(entries));
        }
        return output;
    }

    static bool IsAscii(const Word& word) {
        return std::all_of(word.text.begin(), word.text.end(), [](wchar_t ch) { return ch < 0x80; });
    }

    static bool IsAsciiLetterOrDigit(wchar_t ch) {
        return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') || (ch >= L'0' && ch <= L'9');
    }

    static float Right(Rect bounds) { return bounds.X + bounds.Width; }

    static bool IsBaselinePeriod(const Word& previous, Rect dot) {
        const float height = previous.bounds.Height;
        const float gap = dot.X - Right(previous.bounds);
        return IsAsciiLetterOrDigit(previous.text.back()) &&
               gap >= 0 && gap <= 0.3f * height &&
               dot.Width <= 0.35f * height && dot.Height <= 0.35f * height &&
               std::abs(dot.Y + dot.Height - previous.bounds.Y - height) <= 0.18f * height;
    }

    static bool IsIdeograph(wchar_t ch) { return ch >= 0x3400 && ch <= 0x9fff; }

    static bool HasSplitIdeographs(const Line& line) {
        const auto narrowIdeograph = [](const Word& word) {
            return word.text.size() == 1 && IsIdeograph(word.text.front()) &&
                   word.bounds.Width < 0.72f * word.bounds.Height;
        };
        return std::adjacent_find(line.begin(), line.end(), [&](const Word& left, const Word& right) {
            return narrowIdeograph(left) && narrowIdeograph(right) &&
                   right.bounds.X - Right(left.bounds) <= 0.15f * left.bounds.Height;
        }) != line.end();
    }

    void RetrySplitIdeographs(IWICBitmapSource* source, UINT width, UINT height,
                              std::vector<Line>& lines) const {
        // Resampling can reconnect strokes that the Chinese engine tokenized as separate characters.
        for (const double scale : {0.75, 1.2}) {
            if (std::none_of(lines.begin(), lines.end(), HasSplitIdeographs)) return;
            const auto newWidth = std::max(1u, static_cast<UINT>(width * scale));
            const auto newHeight = std::max(1u, static_cast<UINT>(height * scale));
            if (std::max(newWidth, newHeight) > maxSize_ || (newWidth == width && newHeight == height)) continue;

            ComPtr<IWICBitmapScaler> scaler;
            Check(imaging_->CreateBitmapScaler(scaler.Out()));
            Check(scaler->Initialize(source, newWidth, newHeight, WICBitmapInterpolationModeFant));
            ComPtr<IInspectable> bitmap;
            MakeBitmap(scaler.Get(), bitmap);
            auto retry = Recognize(chinese_.Get(), bitmap.Get());
            if (retry.size() != lines.size()) continue;

            const float xScale = static_cast<float>(width) / newWidth;
            const float yScale = static_cast<float>(height) / newHeight;
            for (std::size_t index = 0; index < lines.size(); ++index) {
                auto& original = lines[index];
                auto& candidate = retry[index];
                if (candidate.size() >= original.size() || !HasSplitIdeographs(original) ||
                    HasSplitIdeographs(candidate)) continue;
                for (auto& word : candidate) {
                    auto& box = word.bounds;
                    box = {box.X * xScale, box.Y * yScale, box.Width * xScale, box.Height * yScale};
                }
                const auto first = original.front().bounds;
                const auto nextFirst = candidate.front().bounds;
                const float tolerance = first.Height * 0.5f;
                if (std::abs(first.X - nextFirst.X) <= tolerance &&
                    std::abs(first.Y - nextFirst.Y) <= tolerance &&
                    std::abs(Right(original.back().bounds) - Right(candidate.back().bounds)) <= tolerance &&
                    std::any_of(candidate.begin(), candidate.end(), [](const Word& word) {
                        return std::any_of(word.text.begin(), word.text.end(), IsIdeograph);
                    })) {
                    original = std::move(candidate);
                }
            }
        }
    }

    static std::wstring Join(const Line& line, bool englishTokens = false) {
        std::wstring text;
        float ideographHeight = 0;
        for (std::size_t index = 0; index < line.size(); ++index) {
            const auto& word = line[index];
            if (index > 0) {
                const auto& previous = line[index - 1].bounds;
                const float gap = word.bounds.X - Right(previous);
                const auto left = text.back();
                const auto right = word.text.front();
                float spaceThreshold = (left >= 0x2000 && right >= 0x2000 ? 0.35f : 0.16f) *
                                       std::max(previous.Height, word.bounds.Height);
                constexpr std::wstring_view wideStops = L"、。，；：！？";
                if (wideStops.find(right) != std::wstring_view::npos) {
                    spaceThreshold = std::max(spaceThreshold, 0.35f * std::max(previous.Height, word.bounds.Height));
                }
                if (wideStops.find(left) != std::wstring_view::npos) {
                    // OCR boxes hug the ink. The right bearing of a fullwidth stop is
                    // part of its own cell, even if the next character is Latin.
                    const auto cell = ideographHeight > 0 ? ideographHeight : word.bounds.Height;
                    const float bearing = std::wstring_view(L"、。，").find(left) != std::wstring_view::npos
                                          ? 0.87f : 0.65f;
                    spaceThreshold = std::max(spaceThreshold, bearing * cell);
                }
                const bool englishBoundary = englishTokens && IsAsciiLetterOrDigit(text.back()) &&
                                             IsAsciiLetterOrDigit(word.text.front());
                if (englishBoundary || gap > spaceThreshold) text += L' ';
            }
            text += word.text;
            if (std::any_of(word.text.begin(), word.text.end(), IsIdeograph)) {
                ideographHeight = word.bounds.Height;
            }
        }
        return text;
    }

    // Keep the Chinese result as the reading order. Use English token boundaries
    // for overlapping Latin runs when both engines agree on the printed characters.
    static Line MergeEnglish(const Line& line, const std::vector<Line>& english) {
        const bool latinOnly = std::all_of(line.begin(), line.end(), [](const Word& word) {
            return std::all_of(word.text.begin(), word.text.end(), [](wchar_t ch) { return ch < 0x80 || (ch >= 0xff01 && ch <= 0xff5e); });
        });
        Line merged;
        for (std::size_t first = 0; first < line.size();) {
            if (!latinOnly && !IsAscii(line[first])) {
                merged.push_back(line[first++]);
                continue;
            }
            std::size_t end = first + 1;
            while (end < line.size() && (latinOnly || IsAscii(line[end]))) ++end;
            Rect span = line[first].bounds;
            std::wstring base;
            for (auto index = first; index < end; ++index) {
                const auto& word = line[index];
                base += word.text;
                const float bottom = std::max(span.Y + span.Height, word.bounds.Y + word.bounds.Height);
                span.Width = std::max(Right(span), Right(word.bounds)) - span.X;
                span.Y = std::min(span.Y, word.bounds.Y);
                span.Height = bottom - span.Y;
            }
            Line matches;
            for (const auto& englishLine : english) {
                for (const auto& word : englishLine) {
                    const Rect box = word.bounds;
                    const float center = box.X + box.Width * 0.5f;
                    const float overlap = std::min(span.Y + span.Height, box.Y + box.Height) -
                                          std::max(span.Y, box.Y);
                    if (center >= span.X && center <= Right(span) &&
                        overlap > std::min(span.Height, box.Height) * 0.5f) matches.push_back(word);
                }
            }
            std::sort(matches.begin(), matches.end(), [](const Word& a, const Word& b) {
                return a.bounds.X < b.bounds.X;
            });
            std::wstring recognized;
            for (const auto& word : matches) recognized += word.text;
            const float edgeTolerance = span.Height * 0.35f;
            // Prefer the English recognizer for a fully covered Latin line. In mixed lines
            // require the spelling to agree so the OCR pass cannot alter Chinese content.
            const bool coversLatinLine = latinOnly && !matches.empty() &&
                                         std::abs(matches.front().bounds.X - span.X) <= edgeTolerance &&
                                         std::abs(Right(matches.back().bounds) - Right(span)) <= edgeTolerance;
            if (!matches.empty() && (base == recognized || coversLatinLine)) {
                merged.push_back({Join(matches, true), span});
            } else {
                merged.insert(merged.end(), line.begin() + first, line.begin() + end);
            }
            first = end;
        }
        return merged;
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

    UINT32 maxSize_ = 0;
    ComPtr<OcrEngine> chinese_;
    ComPtr<OcrEngine> english_;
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

PracticeImport ImportPracticeFile(const std::filesystem::path& path) {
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
                const ImageRecognizer recognizer;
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
