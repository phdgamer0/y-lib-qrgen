// QRgen: QR Code generation (Nayuki's qrcodegen): text, bytes, hand-made segments, version range, mask, ECC boost.
#include "ymmlib.hpp"
#include "qrcodegen.hpp"
using namespace ymmlib;
using namespace qrcodegen;

static QrCode::Ecc eccArg(Args &a, size_t i, const char *fn) {
	long long e = a.has(i) ? a.i(i) : 1;
	if (e < 0 || e > 3)
		throw ValueError(std::string(fn) + ": ecc must be ECC_LEVEL_LOW, _MEDIUM, _QUARTILE or _HIGH (0 to 3), got " + std::to_string(e), a.line, a.col);
	return static_cast<QrCode::Ecc>(e);
}
// qrcodegen reports bad input (too long, bad characters, bad version or mask) as C++ exceptions
template <class F> static Value guard(Args &a, const char *fn, F f) {
	try {
		return f();
	} catch (const LangError &) {
		throw;
	} catch (const std::exception &e) {
		throw ValueError(std::string(fn) + ": " + e.what(), a.line, a.col);
	}
}
static const char *modeName(const QrSegment &s) {
	const auto &m = s.getMode();
	return &m == &QrSegment::Mode::NUMERIC ? "numeric" : &m == &QrSegment::Mode::ALPHANUMERIC ? "alphanumeric" : &m == &QrSegment::Mode::BYTE ? "byte" : &m == &QrSegment::Mode::KANJI ? "kanji" : "eci";
}

extern "C" void YlangLoadModule(std::shared_ptr<Env> env, const std::vector<std::string> &symbols) {
	Module m(env, symbols, "QRgen", "QR Code generation. A code is a square of dark and light modules; error correction level and version (size) can be chosen.");
	m.value("ECC_LEVEL_LOW", Value::Int(0), "int", "Error correction: about 7% of the code may be damaged.");
	m.value("ECC_LEVEL_MEDIUM", Value::Int(1), "int", "Error correction: about 15%. The default.");
	m.value("ECC_LEVEL_QUARTILE", Value::Int(2), "int", "Error correction: about 25%.");
	m.value("ECC_LEVEL_HIGH", Value::Int(3), "int", "Error correction: about 30%.");
	m.value("MIN_VERSION", Value::Int(QrCode::MIN_VERSION), "int", "Smallest version: 21 x 21 modules.");
	m.value("MAX_VERSION", Value::Int(QrCode::MAX_VERSION), "int", "Largest version: 177 x 177 modules.");

	Class &Q = m.cls("QRcode", "A generated QR Code. Fields: Version (1 to 40), Size (modules per side), CorrectionLevel, Mask (0 to 7), BoolArray (tuple of columns: BoolArray[x][y] is true for a dark module).");
	Q.resource([](void *p) { delete static_cast<QrCode *>(p); });
	Class *qp = &Q;
	auto wrap = [qp](const QrCode &qr) {
		Value v = qp->make(new QrCode(qr));
		auto *inst = static_cast<InstanceObject *>(v.ref.get());
		std::vector<Value> cols;
		for (int x = 0; x < qr.getSize(); x++) {
			std::vector<Value> col;
			for (int y = 0; y < qr.getSize(); y++)
				col.push_back(Value::Bool(qr.getModule(x, y)));
			cols.push_back(Value::Tuple(col));
		}
		inst->fields["Version"] = Value::Int(qr.getVersion());
		inst->fields["Size"] = Value::Int(qr.getSize());
		inst->fields["CorrectionLevel"] = Value::Int(static_cast<long long>(qr.getErrorCorrectionLevel()));
		inst->fields["Mask"] = Value::Int(qr.getMask());
		inst->fields["BoolArray"] = Value::Tuple(cols);
		return v;
	};
	Q.method("module", {{"x", "int"}, {"y", "int"}}, "bool", "True when the module at column x, row y is dark. Outside the code the answer is false.", [](Args &a) {
		return Value::Bool(a.handle<QrCode>()->getModule((int)a.i(0), (int)a.i(1)));
	});
	Q.method("toText", {{"border?", "int"}, {"dark?", "str"}, {"light?", "str"}}, "str", "The code as lines of text, one string per module (default \"##\" and two spaces), with a light border (default 2 modules).", [](Args &a) {
		auto *q = a.handle<QrCode>();
		long long b = a.has(0) ? a.i(0) : 2;
		if (b < 0) throw ValueError("QRgen.QRcode.toText: border must not be negative", a.line, a.col);
		std::string dark = a.has(1) ? a.s(1) : "##", light = a.has(2) ? a.s(2) : "  ", out;
		for (long long y = -b; y < q->getSize() + b; y++) {
			for (long long x = -b; x < q->getSize() + b; x++)
				out += q->getModule((int)x, (int)y) ? dark : light;
			out += "\n";
		}
		return Value::String(out);
	});
	Q.method("toSvg", {{"border?", "int"}}, "str", "The code as an SVG document, one unit per module, with a light border (default 4 modules).", [](Args &a) {
		auto *q = a.handle<QrCode>();
		long long b = a.has(0) ? a.i(0) : 4;
		if (b < 0) throw ValueError("QRgen.QRcode.toSvg: border must not be negative", a.line, a.col);
		std::string dim = std::to_string(q->getSize() + b * 2), path;
		for (int y = 0; y < q->getSize(); y++)
			for (int x = 0; x < q->getSize(); x++)
				if (q->getModule(x, y))
					path += std::string(path.empty() ? "" : " ") + "M" + std::to_string(x + b) + "," + std::to_string(y + b) + "h1v1h-1z";
		return Value::String("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\" viewBox=\"0 0 " + dim + " " + dim + "\" stroke=\"none\">\n\t<rect width=\"100%\" height=\"100%\" fill=\"#FFFFFF\"/>\n\t<path d=\"" + path + "\" fill=\"#000000\"/>\n</svg>\n");
	});

	Class &S = m.cls("Segment", "A piece of data in one encoding mode. Made by SegmentNumeric, SegmentAlphanumeric, SegmentBytes, SegmentEci or Segments.");
	S.resource([](void *p) { delete static_cast<QrSegment *>(p); });
	Class *sp = &S;
	S.method("mode", {}, "str", "\"numeric\", \"alphanumeric\", \"byte\", \"kanji\" or \"eci\".", [](Args &a) { return Value::String(modeName(*a.handle<QrSegment>())); });
	S.method("numChars", {}, "int", "Number of characters (bytes in byte mode).", [](Args &a) { return Value::Int(a.handle<QrSegment>()->getNumChars()); });
	S.method("numBits", {}, "int", "Number of data bits.", [](Args &a) { return Value::Int((long long)a.handle<QrSegment>()->getData().size()); });

	m.fn("IsNumeric", {{"text", "str"}}, "bool", "True when the text has only the digits 0 to 9.", [](Args &a) { return Value::Bool(QrSegment::isNumeric(a.s(0).c_str())); });
	m.fn("IsAlphanumeric", {{"text", "str"}}, "bool", "True when the text has only 0-9, A-Z (upper case), space and $ % * + - . / :", [](Args &a) { return Value::Bool(QrSegment::isAlphanumeric(a.s(0).c_str())); });
	m.fn("SegmentNumeric", {{"digits", "str"}}, "Segment", "A segment of decimal digits (3.3 bits per digit).", [sp](Args &a) {
		return guard(a, "QRgen.SegmentNumeric", [&] { return sp->make(new QrSegment(QrSegment::makeNumeric(a.s(0).c_str()))); });
	});
	m.fn("SegmentAlphanumeric", {{"text", "str"}}, "Segment", "A segment of alphanumeric text (5.5 bits per character); see IsAlphanumeric.", [sp](Args &a) {
		return guard(a, "QRgen.SegmentAlphanumeric", [&] { return sp->make(new QrSegment(QrSegment::makeAlphanumeric(a.s(0).c_str()))); });
	});
	m.fn("SegmentBytes", {{"data", "list[int]"}}, "Segment", "A segment of bytes (ints from 0 to 255).", [sp](Args &a) {
		std::string b = bytesOf(a.v(0), "QRgen.SegmentBytes", a.line, a.col);
		return sp->make(new QrSegment(QrSegment::makeBytes(std::vector<std::uint8_t>(b.begin(), b.end()))));
	});
	m.fn("SegmentEci", {{"value", "int"}}, "Segment", "An Extended Channel Interpretation marker (0 to 999999), for example 26 for UTF-8.", [sp](Args &a) {
		return guard(a, "QRgen.SegmentEci", [&] { return sp->make(new QrSegment(QrSegment::makeEci((long)a.i(0)))); });
	});
	m.fn("Segments", {{"text", "str"}}, "list[Segment]", "The text as a list of segments in the most compact single mode (numeric, alphanumeric, or UTF-8 bytes).", [sp](Args &a) {
		std::vector<Value> out;
		for (const auto &s : QrSegment::makeSegments(a.s(0).c_str()))
			out.push_back(sp->make(new QrSegment(s)));
		return Value::List(out);
	});

	m.fn("GenerateQRcode", {{"text", "str"}, {"ecc?", "int"}}, "QRcode", "A QR Code of a text, in the smallest version that fits. The level may be raised when it costs no extra size.", [wrap](Args &a) {
		return guard(a, "QRgen.GenerateQRcode", [&] { return wrap(QrCode::encodeText(a.s(0).c_str(), eccArg(a, 1, "QRgen.GenerateQRcode"))); });
	});
	m.fn("EncodeBinary", {{"data", "list[int]"}, {"ecc?", "int"}}, "QRcode", "A QR Code of bytes (ints from 0 to 255).", [wrap](Args &a) {
		std::string b = bytesOf(a.v(0), "QRgen.EncodeBinary", a.line, a.col);
		return guard(a, "QRgen.EncodeBinary", [&] { return wrap(QrCode::encodeBinary(std::vector<std::uint8_t>(b.begin(), b.end()), eccArg(a, 1, "QRgen.EncodeBinary"))); });
	});
	m.fn("EncodeSegments", {{"segments", "list[Segment]"}, {"ecc?", "int"}, {"minVersion?", "int"}, {"maxVersion?", "int"}, {"mask?", "int"}, {"boostEcc?", "bool"}}, "QRcode",
		"A QR Code of segments, with full control: version range (1 to 40), mask (0 to 7, or -1 to pick the best), and whether the level may be raised for free (default true).", [wrap, sp](Args &a) {
		return guard(a, "QRgen.EncodeSegments", [&] {
			std::vector<QrSegment> segs;
			for (const auto &e : static_cast<ListObject *>(a.v(0).ref.get())->elements)
				segs.push_back(*static_cast<QrSegment *>(sp->handleOf(e, a.line, a.col)));
			return wrap(QrCode::encodeSegments(segs, eccArg(a, 1, "QRgen.EncodeSegments"), a.has(2) ? (int)a.i(2) : QrCode::MIN_VERSION, a.has(3) ? (int)a.i(3) : QrCode::MAX_VERSION, a.has(4) ? (int)a.i(4) : -1, a.has(5) ? a.b(5) : true));
		});
	});
	m.finish();
}
