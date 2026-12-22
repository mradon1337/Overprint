# Wtyczka „Unreal Engine Skills” (sterowanie edytorem przez MCP)

Zbadane 22.12.2026 w dokumentacji repozytorium `EpicGames/unreal-engine-skills-for-claude-code-plugin` i w plikach silnika 5.9.
Jeszcze nieuruchomione w tym projekcie.

## Jak to działa
Edytor Unreala uruchamia serwer MCP (domyślnie `http://127.0.0.1:8000/mcp`), a Claude Code łączy się z nim przez plik `.mcp.json`.
W silniku 5.9 wtyczki `ModelContextProtocol` i `AllToolsets` mają `EnabledByDefault: true`, więc `.uproject` nie wymaga zmian.

## Pierwsze połączenie
1. Upewnij się, że nic nie kompiluje projektu, i otwórz `Overprint.uproject` w edytorze.
2. W konsoli edytora (klawisz `~` lub pole Cmd na dole) wpisz `ModelContextProtocol.StartServer`.
   Na stałe: Project/Editor Settings, „MCP Server”, `Auto Start Server` (`bAutoStartServer`).
3. Wpisz `ModelContextProtocol.GenerateClientConfig ClaudeCode`. Powstanie `.mcp.json` obok `.uproject`. Ręcznie:
   `{"mcpServers":{"unreal-mcp":{"type":"http","url":"http://127.0.0.1:8000/mcp"}}}`
4. Otwórz nową rozmowę w `D:\Overprint` (ta sprzed dodania wtyczki jej nie widzi) i zatwierdź serwer `unreal-mcp`.
5. Próba: wypisz zestawy narzędzi i wykonaj jedno narzędzie, które tylko czyta.

## Używanie
- Kolejność wywołań: `list_toolsets`, `describe_toolset`, `call_tool`.
- Skille: `unreal-mcp` (praca w edytorze), `create-toolset` (własne narzędzia w C++/Pythonie), `unreal-skill` (instrukcje dla agentów w Unrealu).
- Tu przydatne: `NiagaraToolsets` (efekty), `EditorToolset` i `SceneCaptureToolset`, `AnimBlueprintToolset`, `PerfToolset`, `LiveCodingToolset`, `PCGToolset`.

## Zasady
- Przed większą zmianą w edytorze: zapis i commit. Zmiany w assetach są natychmiastowe.
- Otwarty edytor blokuje pełne budowanie w tym samym folderze. Edytor na jednej kopii, kompilujące Sonnety na innych.
- Jeden agent naraz steruje edytorem. Dwa edytory muszą mieć różne porty.
- Serwer nie sprawdza, kto się łączy z tego komputera, a część narzędzi uruchamia dowolny kod. Nie wystawiać portu na zewnątrz.
- W logu paczki gry widać rejestrowanie narzędzi z `AllToolsets`. Przed wersją dla znajomych wyłączyć te wtyczki poza edytorem (sprawdzić `TargetAllowList`).
