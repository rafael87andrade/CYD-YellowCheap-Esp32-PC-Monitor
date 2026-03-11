# CYD-YellowCheap-Esp32-PC-Monitor Dashboard (CYD + Python)

Este projeto permite monitorar métricas do seu PC (CPU, GPU, RAM, Clima, Música) diretamente em um display ESP32 (LilyGo T-Display-S3).

## 🔒 Segurança (Repositório Público)

Este repositório foi configurado para ser **público**. Como medida de segurança:
1. Os arquivos `Dashboard/secrets.h` e `config.py` (com suas senhas reais) estão no `.gitignore` e **não** serão enviados ao GitHub.
2. Foram criados arquivos de modelo (**`.template`**).
3. **Para rodar o projeto**, você deve:
   - Copiar `Dashboard/secrets.h.template` para `Dashboard/secrets.h` e preencher seus dados.
   - Copiar `config.py.template` para `config.py` e preencher seus dados.

## 📁 Estrutura do Projeto

- **`Dashboard/`**: Código do firmware ESP32 (Arduino).
  - `Dashboard.ino`: Arquivo principal.
  - `secrets.h.template`: Modelo para suas credenciais de WiFi e IP.
- **`pc_monitor.py`**: Script Python que envia as métricas para o ESP32 via UDP.
- **`config.py.template`**: Modelo para configurações do Python (IP, chave OpenWeatherMap).
- **`Hardware_Config/`**: Backup vital das configurações da biblioteca `TFT_eSPI`.
- **`Libraries/`**: Bibliotecas Arduino em formato .zip.

## 🚀 Como Começar

### 1. Configuração de Hardware (Arduino IDE)
- Certifique-se de que a biblioteca **TFT_eSPI** está instalada.
- Siga as instruções em `Hardware_Config/README_HARDWARE.md` para configurar o display.

### 2. Firmware (Arduino)
1. Crie o arquivo `Dashboard/secrets.h` a partir do template.
2. Configure o SSID e Password do seu WiFi.
3. Ajuste a placa para **ESP32S3 Dev Module**.
4. Faça o upload para o ESP32.

### 3. Script de Métricas (Python)
1. Instale as dependências:
   ```bash
   pip install -r requirements.txt
   ```
2. Crie o arquivo `config.py` a partir do template.
3. Adicione o IP do seu ESP32 e sua chave do OpenWeatherMap.
4. Execute:
   ```bash
   python pc_monitor.py
   ```

---
© 2026 - Configurações de segurança aplicadas para repositório público.
