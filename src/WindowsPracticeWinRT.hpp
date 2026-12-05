#pragma once

// Windows Runtime ABI declarations missing from the MinGW-w64 SDK.
// Interface IDs and method order come from Microsoft Windows metadata.
namespace PracticeWinRT {
template <typename Result>
struct AsyncOperation : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE SetCompleted(IUnknown*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetCompleted(IUnknown**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(Result**) = 0;
};

inline constexpr GUID kLanguageFactory{0x9b0252ac, 0x0c27, 0x44f8, {0xb7, 0x92, 0x97, 0x93, 0xfb, 0x66, 0xc6, 0x3e}};
struct LanguageFactory : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateLanguage(HSTRING, IInspectable**) = 0;
};

struct OcrResult;
struct OcrEngine : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RecognizeAsync(IInspectable*, AsyncOperation<OcrResult>**) = 0;
};

inline constexpr GUID kOcrEngineStatics{0x5bffa85a, 0x3384, 0x3540, {0x99, 0x40, 0x69, 0x91, 0x20, 0xd4, 0x28, 0xa8}};
struct OcrEngineStatics : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetMaxImageDimension(UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAvailableRecognizerLanguages(IInspectable**) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsLanguageSupported(IInspectable*, boolean*) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryCreateFromLanguage(IInspectable*, OcrEngine**) = 0;
};

struct OcrWord : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetBoundingRect(ABI::Windows::Foundation::Rect*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(HSTRING*) = 0;
};

struct OcrWords : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32, OcrWord**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSize(UINT32*) = 0;
};

struct OcrLine : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetWords(OcrWords**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(HSTRING*) = 0;
};

struct OcrLines : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32, OcrLine**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSize(UINT32*) = 0;
};

struct OcrResult : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetLines(OcrLines**) = 0;
};

inline constexpr GUID kSoftwareBitmap{0x689e0708, 0x7eef, 0x483f, {0x96, 0x3f, 0xda, 0x93, 0x88, 0x18, 0xe0, 0x73}};
inline constexpr GUID kSoftwareBitmapNativeFactoryClass{0x84e65691, 0x8602, 0x4a84, {0xbe, 0x46, 0x70, 0x8b, 0xe9, 0xcd, 0x4b, 0x74}};
inline constexpr GUID kSoftwareBitmapNativeFactory{0xc3c181ec, 0x2914, 0x4791, {0xaf, 0x02, 0x02, 0xd2, 0x24, 0xa1, 0x0b, 0x43}};
struct SoftwareBitmapNativeFactory : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateFromWICBitmap(IWICBitmap*, BOOL, REFIID, void**) = 0;
};

using RandomAccessStream = ABI::Windows::Storage::Streams::IRandomAccessStream;
using AsyncAction = ABI::Windows::Foundation::IAsyncAction;
using Size = ABI::Windows::Foundation::Size;
using Rect = ABI::Windows::Foundation::Rect;

inline constexpr GUID kPdfRenderOptions{0x3c98056f, 0xb7cf, 0x4c29, {0x9a, 0x04, 0x52, 0xd9, 0x02, 0x67, 0xf4, 0x25}};
struct PdfRenderOptions : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetSourceRect(Rect*) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutSourceRect(Rect) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDestinationWidth(UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutDestinationWidth(UINT32) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDestinationHeight(UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE PutDestinationHeight(UINT32) = 0;
};

struct PdfPage : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RenderToStreamAsync(RandomAccessStream*, AsyncAction**) = 0;
    virtual HRESULT STDMETHODCALLTYPE RenderWithOptionsToStreamAsync(RandomAccessStream*, PdfRenderOptions*, AsyncAction**) = 0;
    virtual HRESULT STDMETHODCALLTYPE PreparePageAsync(AsyncAction**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIndex(UINT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSize(Size*) = 0;
};

struct PdfDocument : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetPage(UINT32, PdfPage**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPageCount(UINT32*) = 0;
};

inline constexpr GUID kPdfDocumentStatics{0x433a0b5f, 0xc007, 0x4788, {0x90, 0xf2, 0x08, 0x14, 0x3d, 0x92, 0x25, 0x99}};
struct PdfDocumentStatics : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE LoadFromFileAsync(IInspectable*, AsyncOperation<PdfDocument>**) = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadFromFileWithPasswordAsync(IInspectable*, HSTRING, AsyncOperation<PdfDocument>**) = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadFromStreamAsync(RandomAccessStream*, AsyncOperation<PdfDocument>**) = 0;
};
}  // namespace PracticeWinRT
