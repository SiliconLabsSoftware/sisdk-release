-- Starting in 2026.12, Direct Connect server and LFN parent are optional components
-- rather than part of wisun_stack_ffn. This upgrade adds them to FFN router projects
-- so the selected stack matches releases that previously bundled those features.

local changeset = {}

if slc.is_selected('wisun_stack_ffn') and not slc.is_selected('wisun_br_stack') then
  table.insert(changeset, {
    ['component'] = 'wisun_stack_dc_server',
    ['action'] = 'add',
  })
  table.insert(changeset, {
    ['component'] = 'wisun_lfn_parent',
    ['action'] = 'add',
  })
end

return changeset
