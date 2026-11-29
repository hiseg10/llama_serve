---
description: Rode o llama_serve.exe --status e mostre status de hardware/servidor.
agent: build
---

Build (se preciso) e execute o executável do projeto:

```
powershell -NoProfile -Command "& 'scripts\build.ps1'; & '.\build\llama_serve.exe' --status"
```

Cole a saída (status do servidor, RAM, CPU, GPUs). Sem argumentos o app abre
a bandeja (Fase 4) e fica no message loop. Se o objetivo for testar
o `llama serve` de verdade, use `build\llama_serve.exe --serve` (Fase 3:
cria o `llama.exe` em job object e vigia `GET /health` até o Ctrl+C) — o
`start_llama.vbs` virou modo legado.

$ARGUMENTS
