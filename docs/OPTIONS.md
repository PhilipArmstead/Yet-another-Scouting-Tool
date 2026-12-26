Options
===

These are the available options, their default values and a brief description of what they do. They go in
`%LOCALAPPDATA%\YaST\options.yaml` (paste that into the address bar of a File Explorer window to open it). If there
isn't one yet, the app starts with a copy of any options.yaml that is next to YaST.exe, where earlier versions kept it.
The options file is "hot reloadable" in this app, meaning changes will be reflected upon saving with no restart
necessary.

### Dark mode

Set to `true` to enable dark mode. **Default value** is `dark-mode: false`

### Formations

The formations displayed in the "Best XI" window. Rearrange the list or modify it to suit your tactical needs. **Default
value** is:

```
formations:
  - name: "4-4-2"
    positions: GK DL DC DC DR ML MC MC MR ST ST
  - name: "4-3-3"
    positions: GK DL DC DC DR MC MC MC AML AMR ST
  - name: "4-2-3-1"
    positions: GK DL DC DC DR DM DM AML AMC AMR ST
  - name: "4-2-4 IF"
    positions: GK DL DC DC DR DM DM AML AMR ST ST
```
