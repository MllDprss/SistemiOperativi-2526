SHELL := /bin/bash

.PHONY: all run clean

all: run

run:
	@if ! command -v node >/dev/null 2>&1; then \
		read -p "Node.js non e' installato. Vuoi installare NVM e Node.js (LTS)? [y/N] " ans; \
		if [[ "$$ans" == "y" || "$$ans" == "Y" ]]; then \
			echo "Installazione di NVM in corso..."; \
			curl -o- https://raw.githubusercontent.com/nvm-sh/nvm/v0.39.7/install.sh | bash; \
			export NVM_DIR="$$HOME/.nvm"; \
			[ -s "$$NVM_DIR/nvm.sh" ] && \. "$$NVM_DIR/nvm.sh"; \
			echo "Installazione di Node.js (versione LTS)..."; \
			nvm install --lts; \
			nvm use --lts; \
		else \
			echo "Operazione annullata. Node.js e' necessario per avviare il diagramma."; \
			exit 1; \
		fi; \
	fi; \
	if [ ! -d "node_modules" ]; then \
		echo "Installazione delle dipendenze di React (npm install)..."; \
		npm install; \
	fi; \
	echo "Avvio del diagramma interattivo..."; \
	npm run dev

clean:
	@rm -rf node_modules dist build package-lock.json
	@echo "Pulizia completata."