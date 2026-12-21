# GitHub's runner, with Docker Compose for the deploys it runs.
FROM ghcr.io/actions/actions-runner:2.338.2
COPY --from=docker/compose-bin:v5.6.0 /docker-compose \
  /usr/local/lib/docker/cli-plugins/docker-compose
# Leaves the diagnostic log out of the output.
ENV ACTIONS_RUNNER_PRINT_LOG_TO_STDOUT=
COPY job-started.sh /usr/local/bin/
ENV ACTIONS_RUNNER_HOOK_JOB_STARTED=/usr/local/bin/job-started.sh
COPY entrypoint.sh /usr/local/bin/
ENTRYPOINT ["entrypoint.sh"]
