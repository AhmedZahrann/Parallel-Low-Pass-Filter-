FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends g++ make mpich libmpich-dev && apt-get clean
WORKDIR /project
