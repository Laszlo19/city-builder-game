-- Example of module script logic (not run by the validator).
-- Scripts only talk to the core API, never to other modules directly.

Events.on("Crime.HighCrimeInDistrict", function(district)
  -- Only reacts if Crime is loaded; if it isn't, this event never fires.
  if City.coverage(district.center, "safety") < 0.2 then
    UI.notify("Police.Notify.LowCoverage", { district = district.name })
  end
end)
