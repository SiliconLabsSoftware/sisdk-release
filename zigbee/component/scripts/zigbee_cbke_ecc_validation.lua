--[[
  CBKE requires a real ECC implementation.

  zigbee_cbke_163k1 / zigbee_cbke_283k1 require the zigbee_ecc_* capability.
  The base zigbee package only ships zigbee_ecc_*_stub, which also provides that
  capability, so SLC can resolve CBKE without Certicom and GenerateCbkeKeys fails
  at runtime (e.g. 0x23). Real ECC lives in the zigbee_smart_energy package
  (components zigbee_ecc_163k1 / zigbee_ecc_283k1).

  Fail generation when CBKE is selected but real ECC is not.
--]]

local cbke_enabled = slc.is_selected("zigbee_cbke_163k1")
    or slc.is_selected("zigbee_cbke_283k1")

local real_ecc_enabled = slc.is_selected("zigbee_ecc_163k1")
    or slc.is_selected("zigbee_ecc_283k1")

if cbke_enabled and (not real_ecc_enabled) then
    validation.error(
        "CBKE (zigbee_cbke_163k1 / zigbee_cbke_283k1) requires a real ECC component "
            .. "(zigbee_ecc_163k1 and/or zigbee_ecc_283k1 from the zigbee_smart_energy "
            .. "package). ECC stubs alone are not sufficient for Certificate-Based "
            .. "Key Establishment.",
        validation.target_for_project(),
        "Add zigbee_smart_energy to pkg.slt (or otherwise make zigbee_ecc_163k1 / "
            .. "zigbee_ecc_283k1 available) and ensure one of those components is selected. "
            .. "Do not rely on zigbee_ecc_*_stub for CBKE.",
        nil)
end
