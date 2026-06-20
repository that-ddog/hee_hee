ciao 

sono tutti file di hee_hee

v0.0 è la primissima versione funzionante di mikey, ha diverse cose che ancora non vanno, probabilmente fa ancora rumore perché il dac non si spegne quando non parla.

v1.0 è la versione funzionante, allo stato attuale spegne il dac ogni volta e sopravvive alla prova del cassetto. Ha un salvataggio della distanza particolare in cui se si passa si setta la distanza "corta" come distanza a cui fare riferimento, infatti suona una volta senza sollecitazione, dopo una con la sollecitazione. Inoltre va a decidere il tempo di ogni quanto suonare con una gaussiana. ad ora macello dice la sua ogni 4 volte ed è poco e inoltre tutto con un counter, niente probabilità

v1.1 funziona meglio. ora non ci sono errori dovuti alla distanza che si locka e suona da solo la seconda volta dopo la sollecitazione. Abbiamo un dado di MACELLO_RATE facce, introdotta una debug mode.
per la distanza praticamente alla fine di ogni audio si ritorna in modalità primo ciclo, e in più per assicurarsi che il movimento sia avvenuto davvero e non sia un falso positivo random fa un check dopo 40ms (questa cosa si può serenamente eliminare). Aggiunto anche il volume degli audio.

modificabile è QUELLO CHE DEVI MODIFICARE PER FARE UNA MODIFICA QUALSIASI. 
SI QUALSIASI. 