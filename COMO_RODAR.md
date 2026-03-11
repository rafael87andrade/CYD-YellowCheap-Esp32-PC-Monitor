# Executando o CYD-YellowCheap-Esp32-PC-Monitor

Siga os passos abaixo para preparar o ambiente e rodar o monitor (agora configurado para repositório público).

### 1. Preparar as Chaves
Antes de rodar, você **precisa criar** seus arquivos de configuração a partir dos modelos:
1. Copie `Dashboard/secrets.h.template` para `Dashboard/secrets.h`.
2. Copie `config.py.template` para `config.py`.
3. Preencha seus dados de WiFi e API.

### 2. Instalar as Dependências
Abra o PowerShell na pasta do projeto e execute:
```powershell
pip install -r requirements.txt
```

### 3. Rodar o Script de Métricas
```powershell
python pc_monitor.py
```

---

### Dicas Úteis
- Se o comando `python` não funcionar, tente `py pc_monitor.py`.
- Lembre-se de configurar o hardware no Arduino IDE antes (veja `README.md`).
