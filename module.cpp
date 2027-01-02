// QRgen: QR Code generation (Nayuki's qrcodegen): QrCode and QrSegment objects, text, bytes, hand-made segments,
// version range, mask, ECC boost, raw codewords, text and SVG output.
#include "ymmlib.hpp"
#include "qrcodegen.hpp"
using namespace ymmlib;
using namespace qrcodegen;

enum { NUMERIC = 1, ALPHANUMERIC, BYTE, KANJI, ECI };
static const QrSegment::Mode &modeOf(long long m) {
	return m == NUMERIC ? QrSegment::Mode::NUMERIC : m == ALPHANUMERIC ? QrSegment::Mode::ALPHANUMERIC : m == BYTE ? QrSegment::Mode::BYTE : m == KANJI ? QrSegment::Mode::KANJI : QrSegment::Mode::ECI;
}
static long long modeId(const QrSegment &s) {
	const auto &m = s.getMode();
	return &m == &QrSegment::Mode::NUMERIC ? NUMERIC : &m == &QrSegment::Mode::ALPHANUMERIC ? ALPHANUMERIC : &m == &QrSegment::Mode::BYTE ? BYTE : &m == &QrSegment::Mode::KANJI ? KANJI : ECI;
}
static QrCode::Ecc eccOf(Args &a, size_t i) { return static_cast<QrCode::Ecc>(a.has(i) ? a.i(i) : 1); } // the Ecc enum is checked by the guard; default MEDIUM

// qrcodegen reports bad input (too long, bad characters, bad version or mask) as C++ exceptions
template <class F> static Value guard(Args &a, const std::string &fn, F f) {
	try {
		return f();
	} catch (const LangError &) {
		throw;
	} catch (const std::exception &e) {
		throw ValueError(fn + ": " + e.what(), a.line, a.col);
	}
}
// the C strings of qrcodegen end at the first NUL: refuse text that has one
static std::string textArg(Args &a, size_t i, const std::string &fn) {
	std::string s = a.s(i);
	if (s.find('\0') != std::string::npos)
		throw ValueError(fn + ": the text must not contain a NUL character", a.line, a.col);
	return s;
}
static std::vector<std::uint8_t> byteVec(Args &a, size_t i, const std::string &fn) {
	std::string b = bytesOf(a.v(i), fn, a.line, a.col);
	return std::vector<std::uint8_t>(b.begin(), b.end());
}
static std::string plainColor(Args &a, size_t i, const char *def, const std::string &fn) {
	std::string c = a.has(i) ? a.s(i) : def;
	for (char ch : c)
		if (ch == '"' || ch == '<' || ch == '>' || ch == '&' || ch == '\n')
			throw ValueError(fn + ": a color is text such as #000000, red or rgb(0,0,0)", a.line, a.col);
	return c;
}

extern "C" void YlangLoadModule(std::shared_ptr<Env> env, const std::vector<std::string> &symbols) {
	Module m(env, symbols, "QRgen", "QR Code generation. A code is a square of dark and light modules; the error correction level and the version (size) can be chosen.");
	m.enumeration("Ecc", "Error correction level of a QR Code: how much of the code may be damaged and still be read.", {{"LOW", 0}, {"MEDIUM", 1}, {"QUARTILE", 2}, {"HIGH", 3}});
	m.enumeration("SegmentMode", "How a QrSegment encodes its characters: NUMERIC (digits), ALPHANUMERIC (0-9 A-Z space $ % * + - . / :), BYTE (8 bits each), KANJI, or ECI (a marker that names the character set).", {{"NUMERIC", NUMERIC}, {"ALPHANUMERIC", ALPHANUMERIC}, {"BYTE", BYTE}, {"KANJI", KANJI}, {"ECI", ECI}});

	// ---- QrSegment
	Class &S = m.cls("QrSegment", "A piece of data in one encoding mode. Made by QrSegment.make_numeric, make_alphanumeric, make_bytes, make_eci, make_segments, or by QrSegment(mode, num_chars, data_bits) from bits you made yourself.");
	S.resource([](void *p) { delete static_cast<QrSegment *>(p); });
	Class *sp = &S;
	S.ctor({{"mode", "SegmentMode"}, {"num_chars", "int"}, {"data_bits", "list[int]"}}, "A segment from raw bits: data_bits is a list of 0 and 1. num_chars is the number of characters the bits stand for (bytes in BYTE mode).", [](Args &a) -> void * {
		if (a.i(1) < 0 || a.i(1) > 0x7fffffff)
			throw ValueError("QRgen.QrSegment: num_chars must not be negative", a.line, a.col);
		std::vector<bool> bits;
		for (const auto &e : static_cast<ListObject *>(a.v(2).ref.get())->elements) {
			if (e.type != ValueType::INT || (e.asInt() != 0 && e.asInt() != 1))
				throw ValueError("QRgen.QrSegment: data_bits must hold only 0 and 1", a.line, a.col);
			bits.push_back(e.asInt() == 1);
		}
		return new QrSegment(modeOf(a.i(0)), (int)a.i(1), bits);
	});
	S.staticFn("make_numeric", {{"digits", "str"}}, "QrSegment", "A segment of decimal digits (3.3 bits per digit).", [sp](Args &a) {
		return guard(a, "QRgen.QrSegment.make_numeric", [&] { return sp->make(new QrSegment(QrSegment::makeNumeric(textArg(a, 0, "QRgen.QrSegment.make_numeric").c_str()))); });
	});
	S.staticFn("make_alphanumeric", {{"text", "str"}}, "QrSegment", "A segment of alphanumeric text (5.5 bits per character); see is_alphanumeric.", [sp](Args &a) {
		return guard(a, "QRgen.QrSegment.make_alphanumeric", [&] { return sp->make(new QrSegment(QrSegment::makeAlphanumeric(textArg(a, 0, "QRgen.QrSegment.make_alphanumeric").c_str()))); });
	});
	S.staticFn("make_bytes", {{"data", "list[int]"}}, "QrSegment", "A segment of bytes (ints from 0 to 255).", [sp](Args &a) {
		return sp->make(new QrSegment(QrSegment::makeBytes(byteVec(a, 0, "QRgen.QrSegment.make_bytes"))));
	});
	S.staticFn("make_eci", {{"value", "int"}}, "QrSegment", "An Extended Channel Interpretation marker (0 to 999999), for example 26 for UTF-8.", [sp](Args &a) {
		return guard(a, "QRgen.QrSegment.make_eci", [&] { return sp->make(new QrSegment(QrSegment::makeEci((long)a.i(0)))); });
	});
	S.staticFn("make_segments", {{"text", "str"}}, "list[QrSegment]", "The text as a list of segments in the most compact single mode (numeric, alphanumeric, or UTF-8 bytes). Empty text gives an empty list.", [sp](Args &a) {
		return guard(a, "QRgen.QrSegment.make_segments", [&] {
			std::vector<Value> out;
			for (const auto &s : QrSegment::makeSegments(textArg(a, 0, "QRgen.QrSegment.make_segments").c_str()))
				out.push_back(sp->make(new QrSegment(s)));
			return Value::List(out);
		});
	});
	S.staticFn("is_numeric", {{"text", "str"}}, "bool", "True when the text has only the digits 0 to 9.", [](Args &a) { return Value::Bool(QrSegment::isNumeric(a.s(0).c_str()) && a.s(0).find('\0') == std::string::npos); });
	S.staticFn("is_alphanumeric", {{"text", "str"}}, "bool", "True when the text has only 0-9, A-Z (upper case), space and $ % * + - . / :", [](Args &a) { return Value::Bool(QrSegment::isAlphanumeric(a.s(0).c_str()) && a.s(0).find('\0') == std::string::npos); });
	S.staticFn("total_bits", {{"segments", "list[QrSegment]"}, {"version", "int"}}, "int", "The number of bits the segments take in a code of the version (1 to 40), headers included; -1 when they do not fit (a character count too big for the version).", [sp](Args &a) {
		if (a.i(1) < QrCode::MIN_VERSION || a.i(1) > QrCode::MAX_VERSION)
			throw ValueError("QRgen.QrSegment.total_bits: version must be from 1 to 40, got " + std::to_string(a.i(1)), a.line, a.col);
		std::vector<QrSegment> segs;
		for (const auto &e : static_cast<ListObject *>(a.v(0).ref.get())->elements)
			segs.push_back(*static_cast<QrSegment *>(sp->handleOf(e, a.line, a.col)));
		return Value::Int(QrSegment::getTotalBits(segs, (int)a.i(1)));
	});
	S.method("mode", {}, "SegmentMode", "The encoding mode, a member of SegmentMode.", [](Args &a) { return Value::Int(modeId(*a.handle<QrSegment>())); });
	S.method("mode_bits", {}, "int", "The 4-bit indicator that starts the segment in the code.", [](Args &a) { return Value::Int(a.handle<QrSegment>()->getMode().getModeBits()); });
	S.method("char_count_bits", {{"version", "int"}}, "int", "How many bits the character count takes in a code of the version (1 to 40).", [](Args &a) {
		if (a.i(0) < QrCode::MIN_VERSION || a.i(0) > QrCode::MAX_VERSION)
			throw ValueError("QRgen.QrSegment.char_count_bits: version must be from 1 to 40, got " + std::to_string(a.i(0)), a.line, a.col);
		return Value::Int(a.handle<QrSegment>()->getMode().numCharCountBits((int)a.i(0)));
	});
	S.method("num_chars", {}, "int", "Number of characters (bytes in byte mode).", [](Args &a) { return Value::Int(a.handle<QrSegment>()->getNumChars()); });
	S.method("num_bits", {}, "int", "Number of data bits.", [](Args &a) { return Value::Int((long long)a.handle<QrSegment>()->getData().size()); });
	S.method("data_bits", {}, "list[int]", "The data bits as a list of 0 and 1.", [](Args &a) {
		std::vector<Value> out;
		for (bool b : a.handle<QrSegment>()->getData())
			out.push_back(Value::Int(b ? 1 : 0));
		return Value::List(out);
	});

	// ---- QrCode
	Class &Q = m.cls("QrCode", "A generated QR Code. Made by QrCode.encode_text, encode_binary, encode_segments, or QrCode(version, ecc, data_codewords, mask). Fields: version (1 to 40), size (modules per side, 17 + 4 * version), ecc (the Ecc level, which may be higher than asked for), mask (0 to 7).");
	Q.resource([](void *p) { delete static_cast<QrCode *>(p); });
	Q.property("version", "int", "The version, 1 to 40.", true).property("size", "int", "Modules per side: 17 + 4 * version.", true).property("ecc", "Ecc", "The error correction level; it may be higher than asked for.", true).property("mask", "int", "The mask pattern, 0 to 7.", true);
	Class *qp = &Q;
	auto describe = [](const Value &v, const QrCode &qr) {
		auto *inst = static_cast<InstanceObject *>(v.ref.get());
		inst->fields["version"] = Value::Int(qr.getVersion());
		inst->fields["size"] = Value::Int(qr.getSize());
		inst->fields["ecc"] = Value::Int(static_cast<long long>(qr.getErrorCorrectionLevel()));
		inst->fields["mask"] = Value::Int(qr.getMask());
	};
	auto wrap = [qp, describe](const QrCode &qr) {
		Value v = qp->make(new QrCode(qr));
		describe(v, qr);
		return v;
	};
	Q.constant("MIN_VERSION", Value::Int(QrCode::MIN_VERSION), "int", "Smallest version: 21 x 21 modules.");
	Q.constant("MAX_VERSION", Value::Int(QrCode::MAX_VERSION), "int", "Largest version: 177 x 177 modules.");
	Q.ctor({{"version", "int"}, {"ecc", "Ecc"}, {"data_codewords", "list[int]"}, {"mask", "int"}}, "A code from raw data codewords (bytes, as many as the version and level hold) and a mask (0 to 7, or -1 to pick the best). A low-level door: prefer encode_segments.", [describe](Args &a) -> void * {
		auto *q = static_cast<QrCode *>(nullptr);
		guard(a, "QRgen.QrCode", [&] {
			q = new QrCode((int)a.i(0), static_cast<QrCode::Ecc>(a.i(1)), byteVec(a, 2, "QRgen.QrCode"), (int)a.i(3));
			return Value::None();
		});
		describe(a.all[0], *q);
		return q;
	});
	Q.staticFn("encode_text", {{"text", "str"}, {"ecc?", "Ecc"}}, "QrCode", "A QR Code of a text, in the smallest version that fits. ecc defaults to MEDIUM and is raised when that costs no extra size.", [wrap](Args &a) {
		return guard(a, "QRgen.QrCode.encode_text", [&] { return wrap(QrCode::encodeText(textArg(a, 0, "QRgen.QrCode.encode_text").c_str(), eccOf(a, 1))); });
	});
	Q.staticFn("encode_binary", {{"data", "list[int]"}, {"ecc?", "Ecc"}}, "QrCode", "A QR Code of bytes (ints from 0 to 255).", [wrap](Args &a) {
		return guard(a, "QRgen.QrCode.encode_binary", [&] { return wrap(QrCode::encodeBinary(byteVec(a, 0, "QRgen.QrCode.encode_binary"), eccOf(a, 1))); });
	});
	Q.staticFn("encode_segments", {{"segments", "list[QrSegment]"}, {"ecc?", "Ecc"}, {"min_version?", "int"}, {"max_version?", "int"}, {"mask?", "int"}, {"boost_ecc?", "bool"}}, "QrCode",
		"A QR Code of segments, with full control: version range (1 to 40), mask (0 to 7, or -1 to pick the best), and whether the level may be raised for free (default true).", [wrap, sp](Args &a) {
		return guard(a, "QRgen.QrCode.encode_segments", [&] {
			std::vector<QrSegment> segs;
			for (const auto &e : static_cast<ListObject *>(a.v(0).ref.get())->elements)
				segs.push_back(*static_cast<QrSegment *>(sp->handleOf(e, a.line, a.col)));
			return wrap(QrCode::encodeSegments(segs, eccOf(a, 1), a.has(2) ? (int)a.i(2) : QrCode::MIN_VERSION, a.has(3) ? (int)a.i(3) : QrCode::MAX_VERSION, a.has(4) ? (int)a.i(4) : -1, a.has(5) ? a.b(5) : true));
		});
	});
	Q.method("get_module", {{"x", "int"}, {"y", "int"}}, "bool", "True when the module at column x, row y is dark. Outside the code the answer is false.", [](Args &a) {
		return Value::Bool(a.handle<QrCode>()->getModule((int)a.i(0), (int)a.i(1)));
	});
	Q.method("to_matrix", {}, "list[list[bool]]", "The modules as a list of rows, each a list of bool: true is dark.", [](Args &a) {
		auto *q = a.handle<QrCode>();
		std::vector<Value> rows;
		for (int y = 0; y < q->getSize(); y++) {
			std::vector<Value> row;
			for (int x = 0; x < q->getSize(); x++)
				row.push_back(Value::Bool(q->getModule(x, y)));
			rows.push_back(Value::List(row));
		}
		return Value::List(rows);
	});
	Q.method("to_text", {{"border?", "int"}, {"dark?", "str"}, {"light?", "str"}}, "str", "The code as lines of text, one string per module (default \"##\" and two spaces), with a light border (default 2 modules).", [](Args &a) {
		auto *q = a.handle<QrCode>();
		long long b = a.has(0) ? a.i(0) : 2;
		if (b < 0 || b > 1000)
			throw ValueError("QRgen.QrCode.to_text: border must be from 0 to 1000", a.line, a.col);
		std::string dark = a.has(1) ? a.s(1) : "##", light = a.has(2) ? a.s(2) : "  ", out;
		for (long long y = -b; y < q->getSize() + b; y++) {
			for (long long x = -b; x < q->getSize() + b; x++)
				out += q->getModule((int)x, (int)y) ? dark : light;
			out += "\n";
		}
		return Value::String(out);
	});
	Q.method("to_svg_string", {{"border?", "int"}, {"dark_color?", "str"}, {"light_color?", "str"}}, "str", "The code as an SVG document, one unit per module, with a light border (default 4 modules). Colors default to #000000 and #FFFFFF.", [](Args &a) {
		auto *q = a.handle<QrCode>();
		long long b = a.has(0) ? a.i(0) : 4;
		if (b < 0 || b > 1000)
			throw ValueError("QRgen.QrCode.to_svg_string: border must be from 0 to 1000", a.line, a.col);
		std::string dark = plainColor(a, 1, "#000000", "QRgen.QrCode.to_svg_string"), light = plainColor(a, 2, "#FFFFFF", "QRgen.QrCode.to_svg_string");
		std::string dim = std::to_string(q->getSize() + b * 2), path;
		for (int y = 0; y < q->getSize(); y++)
			for (int x = 0; x < q->getSize(); x++)
				if (q->getModule(x, y))
					path += std::string(path.empty() ? "" : " ") + "M" + std::to_string(x + b) + "," + std::to_string(y + b) + "h1v1h-1z";
		return Value::String("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\" viewBox=\"0 0 " + dim + " " + dim + "\" stroke=\"none\">\n\t<rect width=\"100%\" height=\"100%\" fill=\"" + light + "\"/>\n\t<path d=\"" + path + "\" fill=\"" + dark + "\"/>\n</svg>\n");
	});
	m.finish();
}
