#include <imageanalysis/ImageAnalysis/PixelValueManipulatorData.h>

#include <casacore/casa/BasicSL/String.h>
#include <casacore/casa/Exceptions/Error.h>

using namespace casacore;
namespace casa {
PixelValueManipulatorData::SpectralType PixelValueManipulatorData::spectralType(
	const String& specString
) {

	String spec = specString;
	casacore::ToLowerCaseInPlace(spec);
	static const String def = "default";
	static const String optical = "optical velocity";
	static const String radio = "radio velocity";
	static const String wave = "wavelength";
	static const String air = "air wavelength";
	static const String rel = "relativistic velocity";
	static const String beta = "beta";
	ThrowIf (
		spec == "r",
		"Ambiguous, could be either radio or relativistic"
	);
	if (spec.empty() || def.starts_with(spec)) {
		return DEFAULT;
	}
	else if (optical.starts_with(spec)) {
		return OPTICAL_VELOCITY;
	}
	else if (radio.starts_with(spec)) {
		return RADIO_VELOCITY;
	}
	else if (rel.starts_with(spec) || beta.starts_with(spec)) {
		return RELATIVISTIC;
	}
	else if (wave.starts_with(spec)) {
		return WAVELENGTH;
	}
	else if (air.starts_with(spec)) {
		return AIR_WAVELENGTH;
	}
	else {
		ThrowCc(specString + "does not identify a spectral type");
	}
}

}
