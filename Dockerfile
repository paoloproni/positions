# ---- Stage 1: build the Apache module ----
FROM debian:bookworm AS build

ENV DEBIAN_FRONTEND=noninteractive

# Install development tools
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
	apache2-dev \
	libapr1-dev \
	libaprutil1-dev \
	build-essential \
	libjson-c-dev \
	&& rm -rf /var/lib/apt/lists/*

# Set the working directory
WORKDIR /usr/src/apache_module

# Copy your Apache module source code into the container
COPY ./mod_positions.c .

# Compile the Apache module -c compile -n modulename (no -i: the .so is copied into the runtime stage)
RUN apxs -c -n positions mod_positions.c -Wc,-I/usr/include/json-c -Wl, -ljson-c

# ---- Stage 2: runtime image, only Apache and the module's runtime libraries ----
FROM debian:bookworm

# EXPOSE only documents the container port. The host port is set when the
# container runs, for example with -p 8081:80.
EXPOSE 80

# Install Apache and the json-c runtime library needed by the module
RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
	apache2 \
	libjson-c5 \
	&& apt-get clean \
	&& rm -rf /var/lib/apt/lists/*

# Copy only the compiled module from the build stage
COPY --from=build /usr/src/apache_module/.libs/mod_positions.so /usr/lib/apache2/modules/mod_positions.so

# Update https.conf so Apache loads the positions.conf that loads the compiled module
RUN bash -c 'echo -e "LoadModule positions_module /usr/lib/apache2/modules/mod_positions.so" > /etc/apache2/mods-available/positions.load' && \
    bash -c 'echo -e "<Location /positions>\n  SetHandler positions\n</Location>\n" > /etc/apache2/mods-available/positions.conf' && \
    bash -c 'echo -e "<Location /italiancaps>\n  SetHandler italiancaps\n</Location>\n" > /etc/apache2/mods-available/italiancaps.conf' && \
    bash -c 'echo -e "<Location /tree>\n  SetHandler tree\n</Location>\n" > /etc/apache2/mods-available/tree.conf' && \
    ln -s /etc/apache2/mods-available/positions.load /etc/apache2/mods-enabled/ && \
    ln -s /etc/apache2/mods-available/positions.conf /etc/apache2/mods-enabled/ && \
    ln -s /etc/apache2/mods-available/italiancaps.conf /etc/apache2/mods-enabled/ && \
    ln -s /etc/apache2/mods-available/tree.conf /etc/apache2/mods-enabled/

# Prepare the directories
RUN mkdir -p /tree/italy/emilia-romagna/ravenna/russi/48026 \
	/tree/italy/trentino \
	/cap && \
    ln -s /tree/italy/emilia-romagna/ravenna/russi /cap/48026

COPY ./index.html /var/www/html

WORKDIR /usr/src/apache_module

# Start Apache
CMD ["apachectl", "-D", "FOREGROUND"]
